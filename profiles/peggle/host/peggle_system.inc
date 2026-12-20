// Peggle (NPEG00038): the system calls that SpongeBob, Rengoku II and LEGO Harry Potter
// never used. Included from peggle_kernel.inc, inside spongebob_profile.cpp's anonymous
// namespace, so it sees the file table, async_results and the virtual clock.

// --- Clock (sceRtc) ----------------------------------------------------------------
//
// The date is the computer's local time when the game started, moved forward by the
// game's own clock (virtual_time_us), so it advances with the game, also when paused or
// sped up. A PSP "tick" counts microseconds from 1 January of the year 1.

constexpr std::uint64_t kMicroseconds = 1'000'000u;
// Days from 0001-01-01 to 1970-01-01 (the Unix epoch).
constexpr std::uint64_t kUnixEpochTicks = 719'162ull * 86'400ull * kMicroseconds;

// Local time when the game started, in microseconds since 1970 as if local time were UTC.
std::uint64_t boot_local_unix_us() {
    static const std::uint64_t value = [] {
        const std::time_t now = std::time(nullptr);
        std::tm local{};
#if defined(_WIN32)
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        // timegm-style: read the local calendar fields back as UTC.
        const auto days_from_civil = [](long long y, unsigned m, unsigned d) {
            y -= m <= 2u;
            const long long era = (y >= 0 ? y : y - 399) / 400;
            const unsigned yoe = static_cast<unsigned>(y - era * 400);
            const unsigned doy = (153u * (m + (m > 2u ? -3 : 9)) + 2u) / 5u + d - 1u;
            const unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
            return era * 146097 + static_cast<long long>(doe) - 719468;
        };
        const long long days = days_from_civil(local.tm_year + 1900, static_cast<unsigned>(local.tm_mon + 1),
                                               static_cast<unsigned>(local.tm_mday));
        const long long seconds = days * 86400 + local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
        return static_cast<std::uint64_t>(seconds) * kMicroseconds;
    }();
    return value;
}

std::uint64_t current_local_tick() { return kUnixEpochTicks + boot_local_unix_us() + virtual_time_us; }

// ScePspDateTime: u16 year, month, day, hour, minute, second; u32 microsecond.
void store_date_time(psprecomp::GuestMemory &mem, std::uint32_t at, std::uint64_t tick) {
    const std::uint64_t unix_us = tick - kUnixEpochTicks;
    long long days = static_cast<long long>(unix_us / (86'400ull * kMicroseconds));
    const std::uint64_t in_day = unix_us % (86'400ull * kMicroseconds);
    // civil_from_days (Howard Hinnant's algorithm).
    days += 719468;
    const long long era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
    const unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
    const unsigned mp = (5u * doy + 2u) / 153u;
    const unsigned day = doy - (153u * mp + 2u) / 5u + 1u;
    const unsigned month = mp < 10u ? mp + 3u : mp - 9u;
    const long long year = static_cast<long long>(yoe) + era * 400 + (month <= 2u);
    const std::uint64_t seconds = in_day / kMicroseconds;
    mem.store16(at + 0u, static_cast<std::uint16_t>(year));
    mem.store16(at + 2u, static_cast<std::uint16_t>(month));
    mem.store16(at + 4u, static_cast<std::uint16_t>(day));
    mem.store16(at + 6u, static_cast<std::uint16_t>(seconds / 3600u));
    mem.store16(at + 8u, static_cast<std::uint16_t>(seconds / 60u % 60u));
    mem.store16(at + 10u, static_cast<std::uint16_t>(seconds % 60u));
    mem.store32(at + 12u, static_cast<std::uint32_t>(in_day % kMicroseconds));
}

void register_rtc_hle(psprecomp::Runtime &rt) {
    // sceRtcGetCurrentTick(u64 *tick).
    rt.register_hle("sceRtc", 0x3F7AD767u, [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        const std::uint64_t tick = current_local_tick();
        if (ctx.gpr[4] != 0u) {
            rt.memory().store32(ctx.gpr[4], static_cast<std::uint32_t>(tick));
            rt.memory().store32(ctx.gpr[4] + 4u, static_cast<std::uint32_t>(tick >> 32u));
        }
        ctx.set_gpr(2, 0u);
    });
    // sceRtcGetCurrentClockLocalTime(ScePspDateTime *time).
    rt.register_hle("sceRtc", 0xE7C27D1Bu, [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        if (ctx.gpr[4] != 0u) store_date_time(rt.memory(), ctx.gpr[4], current_local_tick());
        ctx.set_gpr(2, 0u);
    });
}

// --- Files: opening and closing in the background ------------------------------------
//
// As with sceIoReadAsync (rengoku_kernel.inc), the work is done at once and the game's
// later sceIoWaitAsync / sceIoPollAsync finds it finished.

void register_async_open_close_hle(psprecomp::Runtime &rt) {
    // sceIoOpenAsync(path, flags, mode): returns the fd; waiting on it gives the fd again.
    rt.register_hle("IoFileMgrForUser", 0x89AA9906u, [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        psprecomp::AllegrexContext call = ctx;
        rt.invoke_import("IoFileMgrForUser", 0x109F50BCu, call);  // sceIoOpen, same arguments
        const auto fd = static_cast<std::int32_t>(call.gpr[2]);
        ctx.set_gpr(2, call.gpr[2]);
        if (fd >= 0) {
            async_callbacks.erase(fd);  // a new file on a reused fd starts without one
            async_results[fd] = fd;
        }
    });
    // sceIoCloseAsync(fd): close now; waiting on it gives 0.
    rt.register_hle("IoFileMgrForUser", 0xFF5940B6u, [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        const auto fd = static_cast<std::int32_t>(ctx.gpr[4]);
        if (!file_table.files.contains(fd)) { ctx.set_gpr(2, 0x80020323u); return; }  // BADF
        psprecomp::AllegrexContext call = ctx;
        rt.invoke_import("IoFileMgrForUser", 0x810C4BC3u, call);  // sceIoClose
        ctx.set_gpr(2, 0u);
        async_finished(rt, ctx, fd, static_cast<std::int32_t>(call.gpr[2]));
        async_callbacks.erase(fd);
    });
    // sceIoSetAsyncCallback(fd, callback, arg): run it each time an operation on fd
    // finishes. Peggle sets it right after sceIoOpenAsync, which has already finished
    // here, so a result still waiting to be collected is announced at once.
    rt.register_hle("IoFileMgrForUser", 0xA12A0514u, [](psprecomp::Runtime &rt, psprecomp::AllegrexContext &ctx) {
        const auto fd = static_cast<std::int32_t>(ctx.gpr[4]);
        if (!file_table.files.contains(fd)) { ctx.set_gpr(2, 0x80020323u); return; }  // BADF
        async_callbacks[fd] = AsyncCallback{ctx.gpr[5], ctx.gpr[6]};
        ctx.set_gpr(2, 0u);
        if (async_results.contains(fd)) notify_guest_callback(rt, ctx, ctx.gpr[5], ctx.gpr[6]);
    });
    // sceIoChangeAsyncPriority(fd, priority): there is no background thread.
    rt.register_hle("IoFileMgrForUser", 0xB293727Fu,
        [](psprecomp::Runtime &, psprecomp::AllegrexContext &ctx) { ctx.set_gpr(2, 0u); });
}

void register_peggle_system_hle(psprecomp::Runtime &rt) {
    register_rtc_hle(rt);
    register_async_open_close_hle(rt);
    // sceUmdWaitDriveStatWithTimer(state, timeout): the disc is always ready.
    rt.register_hle("sceUmdUser", 0x56202973u,
        [](psprecomp::Runtime &, psprecomp::AllegrexContext &ctx) { ctx.set_gpr(2, 0u); });
}
