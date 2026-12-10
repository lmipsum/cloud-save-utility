// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Stubs.h"
#include "csu_paths.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

// The app's lists and the plugins' state files, as the console has them: the logged-in user's
// lists, those of a user signed out, and the folder row's own file. The folder the folder row opens
// leads to the logged-in user's lists, as Cobra maps it once the user has them.
#define TEST_USER_LISTS "/dev_hdd0/home/00000001/savedata/" CSU_USER_SAVE_FOLDER "/"
constexpr char kLists[] = TEST_USER_LISTS;
constexpr char kRows[] = TEST_USER_LISTS CSU_ROWS_FILE_NAME;
constexpr char kSignedOutLists[] = CSU_SIGNED_OUT_DIR;
constexpr char kSharedLists[] = CSU_LIST_DIR;
constexpr char kTmp[] = CSU_TMP_DIRECTORY;

/** A folder of the PC's that the console paths are in, for one test. */
struct ConsoleFiles
{
    ConsoleFiles()
    {
        char pattern[] = "/tmp/csu-plugin-XXXXXX";
        root = mkdtemp(pattern);
        std::filesystem::create_directories(root + kLists);
        std::filesystem::create_directories(root + kSignedOutLists);
        std::filesystem::create_directories(root + kSharedLists);
        std::filesystem::create_directories(root + kTmp);
        const std::string mapped = root + CSU_CURRENT_DIR;
        std::filesystem::create_directory_symlink(root + kLists,
                                                  mapped.substr(0, mapped.size() - 1));
        stub_set_user(1);
        stub_fs_set_root(root.c_str());
        stub_fs_set_read_cap(0);
        // The stubs count for the whole run; a test answers only for what it left itself.
        openFilesBefore = stub_fs_open_files();
        heapBlocksBefore = stub_heap_blocks();
    }

    ~ConsoleFiles()
    {
        stub_fs_set_read_cap(0);
        std::filesystem::remove_all(root);
    }

    ConsoleFiles(const ConsoleFiles &) = delete;
    ConsoleFiles &operator=(const ConsoleFiles &) = delete;

    void Put(const std::string &path, const std::string &content) const
    {
        std::ofstream(root + path, std::ios::binary) << content;
    }

    std::string Get(const std::string &path) const
    {
        std::ifstream file(root + path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

    bool Has(const std::string &path) const
    {
        return std::filesystem::exists(root + path);
    }

    /** Whether the code under test left no file open and nothing on the VSH's heap since then. */
    bool LeftNothing() const
    {
        return stub_fs_open_files() == openFilesBefore && stub_heap_blocks() == heapBlocksBefore;
    }

    std::string root;
    int openFilesBefore;
    int heapBlocksBefore;
};
