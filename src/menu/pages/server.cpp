#include "pages.hpp"
#include "menu/menu.hpp"

#include <cstdio>

namespace fast::pages {

PageView server_view(const Menu&) noexcept
{
    return {"Server files", 2};
}

Row server_row(const Menu& menu, int index) noexcept
{
    if (index == 0) {
        Row row{.icon = Icon::download, .kind = RowKind::info};
        static char detail[160];
        if (!menu.dump.done) {
            row.label = "No dump yet";
            row.note = "Run the dump below to copy server resources.";
        } else if (menu.dump.empty) {
            row.label = "Dump empty";
            row.note = "No resource folders were found.";
        } else {
            std::snprintf(detail, sizeof(detail), "%u resources, %u files -> %s",
                          menu.dump.resources, menu.dump.files, menu.dump.folder);
            row.label = "Dump complete";
            row.note = detail;
        }
        return row;
    }
    return {.label = "Dump server files", .icon = Icon::download, .kind = RowKind::action,
            .tool = Tool::dump_server, .note = "Copy FasterMP resource folders to a dump folder."};
}

}