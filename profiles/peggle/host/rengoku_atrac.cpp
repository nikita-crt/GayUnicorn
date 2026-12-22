// Rengoku II: the PSP's ATRAC3 / ATRAC3plus music decoder (sceAtrac3plus), on
// FFmpeg's decoders.
//
// The game loads a whole song (a RIFF/WAVE file in Sony's ATRAC format) into its
// memory, hands it to sceAtracSetData, and then asks sceAtracDecodeData for one
// block of PCM at a time (2048 samples for ATRAC3plus), which it sends to the
// audio output. Songs loop: the file's "smpl" chunk says where.
//
// Sample positions follow the PSP library (and PPSSPP, used as the reference for
// the behaviour): the decoder's output starts with a fixed delay (0x170 samples
// for ATRAC3plus, 0x45 for ATRAC3) plus the file's own offset, and the loop
// points and the end are counted from there.

#include "rengoku_atrac.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>
}

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <vector>

namespace spongebob {
namespace {

constexpr std::uint32_t kErrorBadId = 0x80630005u;
constexpr std::uint32_t kErrorNoIdLeft = 0x80630003u;
constexpr std::uint32_t kErrorUnknownFormat = 0x80630006u;
constexpr std::uint32_t kErrorNoData = 0x80630010u;
constexpr std::uint32_t kErrorNoLoopInformation = 0x80630021u;
constexpr std::uint32_t kErrorAllDataDecoded = 0x80630024u;
constexpr std::int32_t kAllDataInMemory = -1;  // "remaining frames" when the whole song is loaded

constexpr std::uint32_t kCodecAtrac3Plus = 0x1000u;
constexpr std::uint32_t kCodecAtrac3 = 0x1001u;

struct Song {
    bool in_use{};
    std::uint32_t codec{kCodecAtrac3Plus};
    std::uint32_t buffer{};       // the file in guest memory
    std::uint32_t buffer_size{};
    bool has_data{};
    std::uint32_t channels{2};
    std::uint32_t sample_rate{44100};
    std::uint32_t frame_bytes{};  // block_align
    std::uint32_t data_offset{};  // of the first frame, from `buffer`
    std::uint32_t data_size{};
    bool streaming{};
    std::uint32_t total_file_size{};  // full RIFF size + 8
    std::uint32_t file_read_pos{};    // bytes of the file received so far
    std::uint32_t ring_write_pos{};   // next write offset in the guest ring buffer
    std::vector<std::uint8_t> stream; // host mirror of streamed file bytes (survives ring wraps and loops)
    std::vector<std::uint8_t> extradata;
    int first_sample{};  // first sample the game hears (decoder delay + file offset)
    int end_sample{};    // last one
    int loop_start{}, loop_end{};  // 0/0 = no loop
    int loop_count{};    // loops left; -1 = forever
    int position{};      // next sample to hand out
    // FFmpeg decoder and the last decoded frame.
    AVCodecContext *decoder{};
    AVPacket *packet{};
    AVFrame *frame{};
    int next_frame{-1};  // frame the decoder will produce next
    int cached_frame{-1};
    int logged_peak{};
    std::vector<std::int16_t> cached;  // stereo, interleaved
};

std::array<Song, 6> songs;

int samples_per_frame(const Song &song) { return song.codec == kCodecAtrac3 ? 1024 : 2048; }

std::uint32_t read32(const std::uint8_t *p) { return p[0] | (p[1] << 8u) | (p[2] << 16u) | (std::uint32_t{p[3]} << 24u); }
std::uint16_t read16(const std::uint8_t *p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8u)); }

void close_decoder(Song &song) {
    if (song.decoder != nullptr) avcodec_free_context(&song.decoder);
    if (song.packet != nullptr) av_packet_free(&song.packet);
    if (song.frame != nullptr) av_frame_free(&song.frame);
    song.next_frame = song.cached_frame = -1;
}

// Read the RIFF/WAVE header: format, frame size, delay, end and loop points.
bool parse_song(Song &song, const std::uint8_t *file, std::uint32_t size, bool allow_partial = false) {
    if (size < 12u || std::memcmp(file, "RIFF", 4) != 0 || std::memcmp(file + 8, "WAVE", 4) != 0) return false;
    song.total_file_size = read32(file + 4) + 8u;
    std::uint32_t at = 12u;
    int file_end_sample = 0, file_offset = 0;
    int loop_start = -1, loop_end = -1;
    bool have_format = false;
    while (at + 8u <= size) {
        const std::uint8_t *chunk = file + at;
        const std::uint32_t chunk_size = read32(chunk + 4);
        const std::uint8_t *body = chunk + 8;
        const std::uint32_t available = std::min(chunk_size, size - at - 8u);
        if (std::memcmp(chunk, "fmt ", 4) == 0 && available >= 16u) {
            const std::uint16_t tag = read16(body);
            song.channels = read16(body + 2);
            song.sample_rate = read32(body + 4);
            song.frame_bytes = read16(body + 12);
            if (tag == 0x0270u) song.codec = kCodecAtrac3;
            else if (tag == 0xFFFEu) song.codec = kCodecAtrac3Plus;
            else return false;
            if (available > 18u) song.extradata.assign(body + 18, body + available);
            have_format = true;
        } else if (std::memcmp(chunk, "fact", 4) == 0 && available >= 4u) {
            file_end_sample = static_cast<int>(read32(body));
            if (available >= 8u) file_offset = static_cast<int>(read32(body + 4));
            if (available >= 12u) file_offset = static_cast<int>(read32(body + 8));
        } else if (std::memcmp(chunk, "smpl", 4) == 0 && available >= 36u) {
            const std::uint32_t loops = read32(body + 28);
            if (loops > 0u && available >= 36u + 24u) {
                loop_start = static_cast<int>(read32(body + 36 + 8));
                loop_end = static_cast<int>(read32(body + 36 + 12));
            }
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            song.data_offset = at + 8u;
            song.data_size = allow_partial ? chunk_size : available;
            if (song.total_file_size < song.data_offset + song.data_size)
                song.total_file_size = song.data_offset + song.data_size;
            break;
        }
        at += 8u + chunk_size + (chunk_size & 1u);
    }
    if (!have_format || song.frame_bytes == 0u || song.data_offset == 0u) return false;
    const int delay = song.codec == kCodecAtrac3 ? 0x45 : 0x170;
    song.first_sample = file_offset + delay;
    const int samples_in_data = static_cast<int>(song.data_size / song.frame_bytes) * samples_per_frame(song);
    song.end_sample = (file_end_sample != 0 ? file_end_sample + song.first_sample : samples_in_data) - 1;
    if (loop_start >= 0 && loop_end > 0) {
        song.loop_start = loop_start + delay;
        song.loop_end = std::min(loop_end + delay, song.end_sample);
    } else {
        song.loop_start = song.loop_end = 0;
    }
    song.position = song.first_sample;
    song.loop_count = 0;
    return true;
}

bool open_decoder(Song &song) {
    close_decoder(song);
    const AVCodec *codec = avcodec_find_decoder(song.codec == kCodecAtrac3 ? AV_CODEC_ID_ATRAC3 : AV_CODEC_ID_ATRAC3P);
    if (codec == nullptr) return false;
    song.decoder = avcodec_alloc_context3(codec);
    song.packet = av_packet_alloc();
    song.frame = av_frame_alloc();
    if (song.decoder == nullptr || song.packet == nullptr || song.frame == nullptr) return false;
    av_channel_layout_default(&song.decoder->ch_layout, static_cast<int>(song.channels));
    song.decoder->sample_rate = static_cast<int>(song.sample_rate);
    song.decoder->block_align = static_cast<int>(song.frame_bytes);
    if (!song.extradata.empty()) {
        song.decoder->extradata = static_cast<std::uint8_t *>(av_mallocz(song.extradata.size() + AV_INPUT_BUFFER_PADDING_SIZE));
        std::memcpy(song.decoder->extradata, song.extradata.data(), song.extradata.size());
        song.decoder->extradata_size = static_cast<int>(song.extradata.size());
    }
    if (avcodec_open2(song.decoder, codec, nullptr) < 0) {
        std::cerr << "[atrac] FFmpeg could not open the decoder\n";
        return false;
    }
    song.next_frame = 0;
    return true;
}

// Decode frame `index` of the song into song.cached (stereo 16-bit). Decoding
// is sequential; to jump (a loop), restart one frame early, as the codec needs
// the previous frame to rebuild the next one.
bool decode_frame(Song &song, const psprecomp::GuestMemory &memory, int index) {
    if (song.cached_frame == index) return true;
    const int frames = static_cast<int>(song.data_size / song.frame_bytes);
    if (index < 0 || index >= frames) return false;
    if (song.decoder == nullptr || index != song.next_frame) {
        if (!open_decoder(song)) return false;
        song.next_frame = std::max(0, index - 1);
    }
    const std::uint8_t *data = nullptr;
    std::size_t data_available = 0u;
    if (!song.stream.empty()) {
        if (song.data_offset >= song.stream.size()) return false;
        data = song.stream.data() + song.data_offset;
        data_available = song.stream.size() - song.data_offset;
    } else {
        data = memory.raw_pointer(song.buffer + song.data_offset, song.data_size);
        data_available = song.data_size;
    }
    if (data == nullptr) return false;
    while (song.next_frame <= index) {
        const int frame_index = song.next_frame++;
        const std::size_t frame_offset = static_cast<std::size_t>(frame_index) * song.frame_bytes;
        if (frame_offset + song.frame_bytes > data_available) return false;
        if (av_new_packet(song.packet, static_cast<int>(song.frame_bytes)) < 0) return false;
        std::memcpy(song.packet->data, data + frame_offset, song.frame_bytes);
        const int sent = avcodec_send_packet(song.decoder, song.packet);
        av_packet_unref(song.packet);
        if (sent < 0) continue;
        if (avcodec_receive_frame(song.decoder, song.frame) < 0) continue;
        if (frame_index != index) continue;
        const int count = song.frame->nb_samples;
        const int channels = song.frame->ch_layout.nb_channels;
        song.cached.assign(static_cast<std::size_t>(samples_per_frame(song)) * 2u, 0);
        for (int i = 0; i < count && i < samples_per_frame(song); ++i) {
            for (int c = 0; c < 2; ++c) {
                const int source_channel = std::min(c, channels - 1);
                float value = 0.0f;
                if (song.frame->format == AV_SAMPLE_FMT_FLTP)
                    value = reinterpret_cast<const float *>(song.frame->extended_data[source_channel])[i];
                else if (song.frame->format == AV_SAMPLE_FMT_FLT)
                    value = reinterpret_cast<const float *>(song.frame->extended_data[0])[i * channels + source_channel];
                const float scaled = std::clamp(value * 32768.0f, -32768.0f, 32767.0f);
                song.cached[static_cast<std::size_t>(i) * 2u + static_cast<std::size_t>(c)] = static_cast<std::int16_t>(scaled);
            }
        }
        const int frame_format = song.frame->format;
        av_frame_unref(song.frame);
        song.cached_frame = index;
        if (song.logged_peak < 3 && std::getenv("PSPRECOMP_AUDIO_DIAG") != nullptr) {
            int peak = 0;
            for (const std::int16_t s : song.cached) peak = std::max(peak, std::abs(static_cast<int>(s)));
            if (peak > 0 || index == 0) {
                ++song.logged_peak;
                std::cerr << "[atrac] decoded frame=" << index << " peak=" << peak
                          << " samples=" << count << " ch=" << channels << " fmt=" << frame_format << "\n";
            }
        }
    }
    return song.cached_frame == index;
}

Song *song_for(std::uint32_t id) {
    if (id >= songs.size() || !songs[id].in_use) return nullptr;
    return &songs[id];
}

std::int32_t remain_frames(const Song &song) {
    if (!song.streaming || song.file_read_pos >= song.total_file_size || song.frame_bytes == 0u)
        return kAllDataInMemory;
    const std::uint64_t decoded_byte =
        song.data_offset + static_cast<std::uint64_t>(std::max(0, song.position) / samples_per_frame(song)) * song.frame_bytes;
    if (song.file_read_pos <= decoded_byte) return 0;
    return static_cast<std::int32_t>((song.file_read_pos - decoded_byte) / song.frame_bytes);
}

void store(psprecomp::Runtime &rt, std::uint32_t address, std::uint32_t value) {
    if (address != 0u) rt.memory().store32(address, value);
}

}  // namespace

void register_atrac_hle(psprecomp::Runtime &rt) {
    // sceAtracSetDataAndGetID(buffer, size): open a song from its first chunk (or whole file).
    rt.register_hle("sceAtrac3plus", 0x7A20E7AFu,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            const std::uint32_t buffer = ctx.gpr[4];
            const std::uint32_t size = ctx.gpr[5];
            const std::uint8_t *file = rt.memory().raw_pointer(buffer, size);
            if (file == nullptr || size < 12u) {
                std::cerr << "[atrac] SetDataAndGetID: bad buffer\n";
                ctx.set_gpr(2, kErrorUnknownFormat);
                return;
            }
            for (std::uint32_t id = 0; id < songs.size(); ++id) {
                if (songs[id].in_use) continue;
                close_decoder(songs[id]);
                songs[id] = Song{};
                Song &song = songs[id];
                song.in_use = true;
                song.buffer = buffer;
                song.buffer_size = size;
                if (!parse_song(song, file, size, true)) {
                    std::cerr << "[atrac] SetDataAndGetID: not an ATRAC file\n";
                    song = Song{};
                    ctx.set_gpr(2, kErrorUnknownFormat);
                    return;
                }
                song.has_data = true;
                song.file_read_pos = std::min(size, song.total_file_size);
                song.streaming = song.file_read_pos < song.total_file_size;
                song.stream.assign(file, file + song.file_read_pos);
                song.ring_write_pos = song.buffer_size > 0u ? (song.file_read_pos % song.buffer_size) : 0u;
                std::cerr << "[atrac] stream id=" << id << " " << (song.codec == kCodecAtrac3 ? "ATRAC3" : "ATRAC3plus")
                          << " " << song.channels << "ch frame=" << song.frame_bytes
                          << " initial=" << song.file_read_pos << "/" << song.total_file_size
                          << " samples=" << song.end_sample - song.first_sample + 1
                          << " loop=" << (song.loop_end != 0 ? std::to_string(song.loop_start - song.first_sample) + "-" +
                                                                  std::to_string(song.loop_end - song.first_sample)
                                                            : std::string("none"))
                          << "\n";
                ctx.set_gpr(2, id);
                return;
            }
            ctx.set_gpr(2, kErrorNoIdLeft);
        });
    // sceAtracGetStreamDataInfo(id, writePtr*, writableBytes*, readOffset*).
    rt.register_hle("sceAtrac3plus", 0x5D268707u,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            if (!song->has_data) { ctx.set_gpr(2, kErrorNoData); return; }
            if (!song->streaming || song->file_read_pos >= song->total_file_size) {
                store(rt, ctx.gpr[5], 0u);
                store(rt, ctx.gpr[6], 0u);
                store(rt, ctx.gpr[7], song->file_read_pos);
                ctx.set_gpr(2, 0u);
                return;
            }
            const std::uint32_t decoded_byte =
                song->data_offset + static_cast<std::uint32_t>(std::max(0, song->position) / samples_per_frame(*song)) * song->frame_bytes;
            const std::uint32_t buffered =
                song->file_read_pos > decoded_byte ? std::min(song->buffer_size, song->file_read_pos - decoded_byte) : 0u;
            const std::uint32_t free_total = song->buffer_size - buffered;
            const std::uint32_t till_end = song->buffer_size - song->ring_write_pos;
            const std::uint32_t remaining = song->total_file_size - song->file_read_pos;
            const std::uint32_t writable = std::min({free_total, till_end, remaining});
            store(rt, ctx.gpr[5], song->buffer + song->ring_write_pos);
            store(rt, ctx.gpr[6], writable);
            store(rt, ctx.gpr[7], song->file_read_pos);
            ctx.set_gpr(2, 0u);
        });
    // sceAtracAddStreamData(id, bytesToAdd).
    rt.register_hle("sceAtrac3plus", 0x7DB31251u,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            if (!song->has_data) { ctx.set_gpr(2, kErrorNoData); return; }
            const std::uint32_t requested = ctx.gpr[5];
            if (song->file_read_pos < song->total_file_size && requested > 0u) {
                const std::uint32_t remaining = song->total_file_size - song->file_read_pos;
                const std::uint32_t till_end = song->buffer_size - song->ring_write_pos;
                const std::uint32_t copy_bytes = std::min({requested, remaining, till_end});
                const std::uint8_t *src = rt.memory().raw_pointer(song->buffer + song->ring_write_pos, copy_bytes);
                if (src != nullptr && copy_bytes > 0u) {
                    song->stream.insert(song->stream.end(), src, src + copy_bytes);
                    song->file_read_pos += copy_bytes;
                    song->ring_write_pos = song->buffer_size > 0u ? ((song->ring_write_pos + copy_bytes) % song->buffer_size) : 0u;
                    if (std::getenv("PSPRECOMP_AUDIO_DIAG") != nullptr)
                        std::cerr << "[atrac] refill id=" << ctx.gpr[4] << " +" << copy_bytes
                                  << " (" << song->file_read_pos << "/" << song->total_file_size << ")\n";
                }
            }
            ctx.set_gpr(2, 0u);
        });
    // sceAtracGetRemainFrame(id, remainFrames*).
    rt.register_hle("sceAtrac3plus", 0x9AE849A7u,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            if (!song->has_data) { ctx.set_gpr(2, kErrorNoData); return; }
            store(rt, ctx.gpr[5], static_cast<std::uint32_t>(remain_frames(*song)));
            ctx.set_gpr(2, 0u);
        });
    // sceAtracGetAtracID(codec): reserve a decoder slot.
    rt.register_hle("sceAtrac3plus", 0x780F88D1u,
        [](psprecomp::Runtime &, psprecomp::AllegrexContext &ctx) {
            const std::uint32_t codec = ctx.gpr[4];
            if (codec != kCodecAtrac3Plus && codec != kCodecAtrac3) { ctx.set_gpr(2, kErrorUnknownFormat); return; }
            for (std::uint32_t id = 0; id < songs.size(); ++id) {
                if (songs[id].in_use) continue;
                close_decoder(songs[id]);
                songs[id] = Song{};
                songs[id].in_use = true;
                songs[id].codec = codec;
                ctx.set_gpr(2, id);
                return;
            }
            ctx.set_gpr(2, kErrorNoIdLeft);
        });
    // sceAtracReleaseAtracID(id).
    rt.register_hle("sceAtrac3plus", 0x61EB33F5u,
        [](psprecomp::Runtime &, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            close_decoder(*song);
            *song = Song{};
            ctx.set_gpr(2, 0u);
        });
    // sceAtracSetData(id, buffer, size): the whole song is in memory.
    rt.register_hle("sceAtrac3plus", 0x0E2A73ABu,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            const std::uint8_t *file = rt.memory().raw_pointer(ctx.gpr[5], ctx.gpr[6]);
            close_decoder(*song);
            song->buffer = ctx.gpr[5];
            song->buffer_size = ctx.gpr[6];
            song->extradata.clear();
            if (file == nullptr || !parse_song(*song, file, ctx.gpr[6])) {
                std::cerr << "[atrac] SetData: not an ATRAC file\n";
                ctx.set_gpr(2, kErrorUnknownFormat);
                return;
            }
            song->has_data = true;
            std::cerr << "[atrac] song id=" << ctx.gpr[4] << " " << (song->codec == kCodecAtrac3 ? "ATRAC3" : "ATRAC3plus")
                      << " " << song->channels << "ch frame=" << song->frame_bytes << " samples="
                      << song->end_sample - song->first_sample + 1 << " loop="
                      << (song->loop_end != 0 ? std::to_string(song->loop_start - song->first_sample) + "-" +
                                                    std::to_string(song->loop_end - song->first_sample)
                                              : std::string("none"))
                      << "\n";
            ctx.set_gpr(2, 0u);
        });
    // sceAtracSetLoopNum(id, loops): -1 = forever.
    rt.register_hle("sceAtrac3plus", 0x868120B5u,
        [](psprecomp::Runtime &, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            if (!song->has_data) { ctx.set_gpr(2, kErrorNoData); return; }
            if (song->loop_end == 0) { ctx.set_gpr(2, kErrorNoLoopInformation); return; }
            song->loop_count = static_cast<std::int32_t>(ctx.gpr[5]);
            ctx.set_gpr(2, 0u);
        });
    // sceAtracDecodeData(id, out, samples*, finished*, remaining frames*).
    rt.register_hle("sceAtrac3plus", 0x6A8C3CD5u,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            if (!song->has_data) { ctx.set_gpr(2, kErrorNoData); return; }
            const std::uint32_t out = ctx.gpr[5];
            if (song->position > song->end_sample) {
                store(rt, ctx.gpr[6], 0u);
                store(rt, ctx.gpr[7], 1u);
                store(rt, ctx.gpr[8], static_cast<std::uint32_t>(kAllDataInMemory));
                ctx.set_gpr(2, kErrorAllDataDecoded);
                return;
            }
            const int per_frame = samples_per_frame(*song);
            const bool looping = song->loop_count != 0 && song->loop_end != 0 && song->position <= song->loop_end;
            int count = per_frame - song->position % per_frame;  // up to the end of this frame
            count = std::min(count, song->end_sample - song->position + 1);
            if (looping) count = std::min(count, song->loop_end - song->position + 1);
            if (out != 0u) {
                std::uint8_t *destination = rt.memory().raw_pointer(out, static_cast<std::uint32_t>(count) * 4u);
                const int frame = song->position / per_frame;
                if (destination != nullptr) {
                    if (decode_frame(*song, rt.memory(), frame)) {
                        const std::size_t first = static_cast<std::size_t>(song->position % per_frame) * 2u;
                        std::memcpy(destination, song->cached.data() + first, static_cast<std::size_t>(count) * 4u);
                    } else {
                        std::memset(destination, 0, static_cast<std::size_t>(count) * 4u);
                    }
                }
            }
            song->position += count;
            if (looping && song->position > song->loop_end) {
                song->position = song->loop_start;
                if (song->loop_count > 0) --song->loop_count;
            }
            store(rt, ctx.gpr[6], static_cast<std::uint32_t>(count));
            store(rt, ctx.gpr[7], song->position > song->end_sample ? 1u : 0u);
            store(rt, ctx.gpr[8], static_cast<std::uint32_t>(remain_frames(*song)));
            ctx.set_gpr(2, 0u);
        });
    // sceAtracGetSoundSample(id, end*, loopStart*, loopEnd*): counted from the first heard sample.
    rt.register_hle("sceAtrac3plus", 0xA2BBA8BEu,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            if (!song->has_data) { ctx.set_gpr(2, kErrorNoData); return; }
            store(rt, ctx.gpr[5], static_cast<std::uint32_t>(song->end_sample - song->first_sample));
            const bool loops = song->loop_end != 0;
            store(rt, ctx.gpr[6], loops ? static_cast<std::uint32_t>(song->loop_start - song->first_sample) : 0xFFFFFFFFu);
            store(rt, ctx.gpr[7], loops ? static_cast<std::uint32_t>(song->loop_end - song->first_sample) : 0xFFFFFFFFu);
            ctx.set_gpr(2, 0u);
        });
    // sceAtracGetMaxSample(id, max*): samples per DecodeData call.
    rt.register_hle("sceAtrac3plus", 0xD6A5F2F7u,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            store(rt, ctx.gpr[5], static_cast<std::uint32_t>(samples_per_frame(*song)));
            ctx.set_gpr(2, 0u);
        });
    // sceAtracGetInternalErrorInfo(id, error*): no errors.
    rt.register_hle("sceAtrac3plus", 0xE88F759Bu,
        [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
            Song *song = song_for(ctx.gpr[4]);
            if (song == nullptr) { ctx.set_gpr(2, kErrorBadId); return; }
            store(rt, ctx.gpr[5], 0u);
            ctx.set_gpr(2, 0u);
        });
}

}  // namespace spongebob
