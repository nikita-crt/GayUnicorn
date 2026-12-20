#include "history.hpp"

#include <cstring>

namespace gayunicorn {

// From the project's research document, "Historia de Peggle en PlayStation Portable: origen,
// adaptación y lanzamiento" (20 December 2026), and from what can be read on the disc itself.
// Players' reviews are reported as what they say, not as checked facts.
const std::vector<HistoryChapter> &history_chapters() {
    static const std::vector<HistoryChapter> chapters = {
        {"Peggle",
         {
             "Peggle is a casual game by PopCap Games, released for Windows on 27 February 2007. The player fires a "
             "ball at a board of pegs and has to clear every orange one before running out of shots. Its Adventure "
             "mode has 55 levels and ten \"masters\" with powers of their own.",
             "How the game began is well documented in interviews with the people who made it. The PSP version, on "
             "the other hand, had little coverage, and what is known about it is scattered or contradictory.",
             "@dates",
         }},
        {"Pachinko, physics and 300 versions (2004-2007)",
         {
             "Peggle grew out of designer Sukhbir Sidhu's interest in pachinko, a Japanese machine that depends "
             "mostly on chance (Smith, 2010). The project started in 2004, when programmer Brian Rothstein wrote a "
             "simple two-dimensional physics engine (Smith, 2011). Combining that engine with ideas from pinball "
             "balanced luck and skill.",
             "The team tried some 300 variations and used working titles such as Thunderball and Pego (Smith, 2011). "
             "The physics was the hardest part: Rothstein had to rewrite the engine once the final design was "
             "settled (McElroy, 2007).",
         }},
        {"On the way to PlayStation (2009)",
         {
             "In January 2009, Sony Online Entertainment (SOE) and PopCap agreed to bring five games to the "
             "PlayStation Network, Peggle among them (Fahey, 2009). The PS3 version went on sale on 19 November "
             "2009 (PopCap Games, 2009).",
             "At that point the only link with the PSP was Remote Play. Michael Santora, associate producer at "
             "PopCap, explained that it streamed the picture from the PS3, and that the game could not be installed "
             "on the handheld (Santora, 2009).",
         }},
        {"Peggle on the PSP (November 2010)",
         {
             "Santora (2010) announced the native version on Friday 12 November 2010: out the following Tuesday, "
             "for 9.99 dollars. The North American store update of 16 November confirms it (Edwards, 2010a). "
             "Europe's update the same week had it for 6.29 pounds or 7.99 euros (Edwards, 2010b).",
             "PopCap said the PSP edition had all of the original masters, challenges and Adventure levels, and that "
             "fitting the game to the small screen and the controls took a long time (Santora, 2010). The "
             "announcement did not mention multiplayer or Peggle Nights.",
             "@versions",
         }},
        {"How it was received",
         {
             "The press met the announcement with some reserve. Yoon (2010) felt that, coming so late, the price was "
             "hard to justify without extra content.",
             "Metacritic's users gave it 7.8 out of 10, from just four ratings. A 2012 review gave it 10, while noting "
             "fewer multiplayer options than on the PS3. Another, from 2021, gave it 6 and reported slowdowns with "
             "Master Hu, and that it had no Spanish (Metacritic, n.d.). No average critics' score for the PSP was found.",
             "Peggle for the PSP was a late port, faithful to the original's single-player content but apparently more "
             "limited than the PS3 version. It came three years and eight months after the Windows release, and it was "
             "not the first handheld edition: the Nintendo DS and iOS had theirs in 2009.",
         }},
        {"Three release dates",
         {
             "The sources give three different dates for the PSP version:",
             "- 11 February 2010: on Wikipedia's page, with no reference.",
             "- 15 November 2010: on GameFAQs and HonestGamers.",
             "- 16 November 2010: follows from PopCap's announcement (Santora, 2010) and matches the store's update "
             "(Edwards, 2010a).",
             "The third is the best supported. The February date does not fit the press of November 2010, which "
             "described the game as not yet out on the PSP (Yoon, 2010).",
             "# What is still unknown",
             "No sales figures, technical credits or information about the engine used on the PSP were found. The "
             "multiplayer and performance differences rest on two players' reviews and have not been checked in the "
             "game. The sources also disagree on how long the original took: Smith (2011) speaks of four months of "
             "concept and about three years of work, Wikipedia of about two years.",
         }},
        {"What the disc says",
         {
             "The game itself adds a few things. Its PARAM.SFO calls it Peggle, ID NPEG00038, version 1.00, for system "
             "software 6.20, and its title screen reads \"(c)2007, 2010 PopCap Games, Inc.\"",
             "The program keeps the folders it was built from: D:\\Projects\\PopCap\\PegglePSP, with PopCap's "
             "SexyAppFramework next to the game's Source, and a \"PSP\" folder in each for what had to change. The data "
             "keeps the PC version's file names: every picture is named .jpg but is a GIM, the PSP's own format, and "
             "the sounds are named .mp2 but are VAG.",
             "Its text, strings.xml, is the one the console versions share: it begins with a comment, \"New PS3 "
             "Strings\", its credits have a line for the \"Xbox Adaptation\", and a line about Xbox LIVE leaderboards "
             "is still there, turned off in a comment. The help looks lines up by the PC game's words (\"Righty-clicky "
             "speeds up the board!\") and shows the PSP's (\"The Square button speeds up the board!\").",
             "In stages.cfg, each stage still starts with a comment from while it was being made, and some name the "
             "powers differently: Kat Tut's stage is \"Bumpers\", Splork's \"Exploder\", Renfield's \"Wraparound\", "
             "Tula's \"Fevertron\" and Warren's \"Slot Machine\".",
             "@disc",
         }},
        {"Sources",
         {
             "Edwards, L. (2010a, November 16). PlayStation Store global update - November 16, 2010. PlayStation LifeStyle.",
             "Edwards, L. (2010b, November 16). PlayStation Store global update - November 16, 2010: European update. "
             "PlayStation LifeStyle.",
             "Fahey, M. (2009, January 29). SOE brings PopCap titles to the PlayStation Network. Kotaku.",
             "GameFAQs. (n.d.). Peggle media for PSP.",
             "HonestGamers. (n.d.). Peggle (PSP).",
             "McElroy, J. (2007, March 28). Peggle: How a spark started a fever. Gamezebo.",
             "Metacritic. (n.d.). Peggle PSP user reviews.",
             "Peggle. (n.d.). In Wikipedia.",
             "PopCap Games. (2009, November 17). Peggle Nights for XBLA, Peggle + Nights for PSN [Press release]. GameZone.",
             "Santora, M. (2009, November 16). Coming to PSN this week: Peggle & Peggle Nights. PlayStation Blog.",
             "Santora, M. (2010, November 12). Peggle hits PSP on Tuesday, is addicting. PlayStation Blog.",
             "Smith, G. (2010, November 4). The making of Peggle. PC Gamer.",
             "Smith, G. (2011, July 16). Smart casual: How PopCap conquered casual gaming. PC Gamer.",
             "Yoon, A. (2010, November 13). Peggle bounces onto PSP on Tuesday for $9.99. Engadget.",
             "The disc itself: PARAM.SFO, peggle.xpr's .cfg files, strings.xml and the program's own strings.",
             "PopCap Games made Peggle; Gay Unicorn is a fan project, not made or endorsed by PopCap Games.",
         }},
    };
    return chapters;
}

const HistoryTable *history_table(const char *name) {
    static const HistoryTable dates = {
        {"Date", "What happened", "Source"},
        {
            {"2004", "Work starts on Rothstein's engine", "Smith (2011)"},
            {"27 February 2007", "Released for Windows", "\"Peggle\" (n.d.)"},
            {"29 January 2009", "The SOE-PopCap deal is reported", "Fahey (2009)"},
            {"19 November 2009", "Released on the PS3", "PopCap Games (2009)"},
            {"12 November 2010", "The PSP version is announced", "Santora (2010)"},
            {"16 November 2010", "Released on the PSP in North America", "Edwards (2010a)"},
        },
    };
    static const HistoryTable versions = {
        {"", "PS3 (2009)", "PSP (2010)"},
        {
            {"Adventure levels", "55", "All of the original ones"},
            {"Masters", "10", "All of the original ones"},
            {"Challenges", "75", "All of the original ones"},
            {"Multiplayer", "Duel (2 players) and Peg Party (up to 4)", "Missing or reduced, players say"},
            {"Peggle Nights", "A 4.99-dollar expansion", "Not supported, one player says"},
            {"US price", "9.99 dollars", "9.99 dollars"},
            {"Publisher", "SOE", "PopCap Games"},
        },
    };
    static const HistoryTable disc = {
        {"On the disc", "", ""},
        {
            {"The game's data", "data/peggle.xpr", "531 files: pictures, sounds, boards, fonts, the .cfg files"},
            {"Backgrounds", "data/data.xpr", "The boards' backgrounds, their thumbnails and the story's pictures"},
            {"Languages", "data/en, fr, de, it, es.xpr", "strings.xml and the pictures with words on them"},
            {"Music", "music/*.at3", "65 pieces, ATRAC3plus: the opening, the morning, Ode to Joy and 62 beats"},
            {"Program", "EBOOT.BIN", "Encrypted on the disc"},
        },
    };
    if (std::strcmp(name, "@dates") == 0) return &dates;
    if (std::strcmp(name, "@versions") == 0) return &versions;
    if (std::strcmp(name, "@disc") == 0) return &disc;
    return nullptr;
}

}  // namespace gayunicorn
