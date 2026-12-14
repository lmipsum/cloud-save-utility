// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/XmbView.h"

#include <cctype>
#include <cstddef>

namespace
{
const char kSortLetters[] = "dt";
const char kGroupLetters[] = "ta";
const XmbView kDefaultView{XmbSort::DateNewest, XmbGroup::ByTitle};

char SortLetter(XmbSort sort)
{
    return kSortLetters[static_cast<std::size_t>(sort)];
}

char GroupLetter(XmbGroup group)
{
    return kGroupLetters[static_cast<std::size_t>(group)];
}

/**
 * A view's letter as a file's name has it, by the plugins' rule (xmb_view_file_letter() in
 * plugin/launcher_menu/xmb_view.h).
 */
char FileLetter(char letter)
{
    return static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
}

/**
 * A variant's name: its stem, the view's letters and the suffix, which make it as long as the file
 * of the lists' own name.
 */
std::string VariantName(const char *stem, XmbSort sort, XmbGroup group)
{
    return stem + std::string(1, FileLetter(SortLetter(sort))) + FileLetter(GroupLetter(group)) +
           CSU_LIST_SUFFIX;
}
} // namespace

XmbView ParseXmbView(const std::string &text)
{
    std::string letters = text;
    while (!letters.empty() && (letters.back() == '\n' || letters.back() == '\r'))
    {
        letters.pop_back();
    }
    if (letters.size() != 2)
    {
        return kDefaultView;
    }
    XmbView view = kDefaultView;
    for (const XmbSort sort : xmbSorts)
    {
        if (SortLetter(sort) == letters[0])
        {
            view.sort = sort;
        }
    }
    for (const XmbGroup group : xmbGroups)
    {
        if (GroupLetter(group) == letters[1])
        {
            view.group = group;
        }
    }
    return view;
}

std::string XmbMenuVariant(const XmbView &view)
{
    return VariantName(CSU_MENU_LIST_STEM, view.sort, view.group);
}

std::string XmbSavesVariant(const XmbView &view)
{
    return VariantName(CSU_SAVES_LIST_STEM, view.sort, view.group);
}

std::string XmbGamesVariant(XmbSort sort)
{
    return VariantName(CSU_GAMES_LIST_STEM, sort, XmbGroup::ByTitle);
}

std::string XmbSelectView(XmbSort sort, const std::string &titleId)
{
    const std::string all = CSU_SELECT_VIEW_STEM + std::string(1, SortLetter(sort));
    return titleId.empty() ? all : all + CSU_SELECT_GAME_SEPARATOR + titleId;
}

std::string XmbSelectFile(XmbSort sort)
{
    return CSU_SELECT_LIST_STEM + std::string(1, FileLetter(SortLetter(sort))) + CSU_LIST_SUFFIX;
}
