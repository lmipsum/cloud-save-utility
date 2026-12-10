// SPDX-License-Identifier: GPL-3.0-or-later
#include "XmbFixtures.h"

#include "sync/GameName.h"

const XmbPlace kXmbPlace{"/dev_hdd0/home/00000001/savedata/CSUT00001-DATA/",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/scripts/",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/act.txt",
                         "/dev_hdd0/tmp/csu/launch",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/cloud_folder.png",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/utility_folder.png",
                         "/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/view.txt"};
const XmbPlace kSignedOutPlace{"/dev_hdd0/game/CSUT00001DATA/USRDIR/xmb/signout/",
                               kXmbPlace.sharedDirectory,
                               kXmbPlace.scriptDirectory,
                               kXmbPlace.actionFile,
                               kXmbPlace.launchRequest,
                               kXmbPlace.cloudIcon,
                               kXmbPlace.folderIcon,
                               kXmbPlace.viewFile};
const XmbView kNewestByTitle{XmbSort::DateNewest, XmbGroup::ByTitle};

bool TableHasIcon(const std::string &list, const std::string &key, const std::string &icon)
{
    const std::size_t table = list.find("<Table key=\"" + key + "\">");
    const std::size_t pair = list.find("<Pair key=\"icon\"><String>" + icon + "</String>", table);
    return table != std::string::npos && pair < list.find("</Table>", table);
}

XmbSave ListedSave(const std::string &name, const std::string &title, const std::string &subtitle,
                   bool downloaded, const std::string &modified)
{
    XmbSave save;
    save.name = name;
    save.title = title;
    save.subtitle = subtitle;
    save.info = subtitle;
    save.modified = modified;
    save.titleId = TitleId(name);
    save.downloaded = downloaded;
    return save;
}

std::vector<XmbGame> SortableGames()
{
    return {
        XmbGame{"Alpha",
                "BLES00001",
                {ListedSave("BLES00001-A", "Alpha", "Zeta", false, "2026-03-01T10:00:00.000Z"),
                 ListedSave("BLES00001-B", "Alpha", "Beta", true, "2026-01-01T10:00:00.000Z")}},
        XmbGame{"beta",
                "BLUS00002",
                {ListedSave("BLUS00002-C", "beta", "Alpha", false, "2026-02-01T10:00:00.000Z")}}};
}
