#pragma once
// The launcher's History page: Peggle and its PSP version, in chapters, kept to
// the project's research document and what can be read on the disc itself.
//
// A paragraph is plain text, except:
//   "> ..."   a quotation           "- ..."   a list item
//   "# ..."   a small heading       "@dates", "@versions", "@disc"   a table

#include <vector>

namespace gayunicorn {

struct HistoryChapter {
    const char *title;
    std::vector<const char *> paragraphs;
};

const std::vector<HistoryChapter> &history_chapters();

struct HistoryTable {
    std::vector<const char *> header;
    std::vector<std::vector<const char *>> rows;
};
// "@dates", "@versions", "@disc"; null when unknown.
const HistoryTable *history_table(const char *name);

}  // namespace gayunicorn
