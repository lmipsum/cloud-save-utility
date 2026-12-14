// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The console's folders for a plugin test, made under a temporary folder of the PC's that the
 * fakes map console paths to (Fakes.h).
 */
#pragma once

#include "Fakes.h"
#include "csu_paths.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

/** The logged-in user's savedata folder, without its last slash. */
#define TEST_USER_SAVEDATA "/dev_hdd0/home/00000001/savedata"

/**
 * The app's lists and the plugins' state files, as the console has them: the logged-in user's
 * lists, those of a user signed out, and the folder row's own file. The folder the folder row opens
 * leads to the logged-in user's lists, as Cobra maps it once the user has them. The state files'
 * folder is there as the launcher made it once the XMB was up.
 */
#define TEST_USER_LISTS TEST_USER_SAVEDATA "/" CSU_USER_SAVE_FOLDER "/"
constexpr char kLists[] = TEST_USER_LISTS;
constexpr char kRows[] = TEST_USER_LISTS CSU_ROWS_FILE_NAME;
constexpr char kSignedOutLists[] = CSU_SIGNED_OUT_DIR;
constexpr char kShared[] = CSU_XMB_DIR;
constexpr char kTmp[] = CSU_TMP_DIR;

/** A folder of the PC's that the console paths are in, for one test. */
struct ConsoleFiles
{
    ConsoleFiles()
    {
        char pattern[] = "/tmp/csu-plugin-XXXXXX";
        root = mkdtemp(pattern);
        std::filesystem::create_directories(root + kLists);
        std::filesystem::create_directories(root + kSignedOutLists);
        std::filesystem::create_directories(root + kShared);
        std::filesystem::create_directories(root + kTmp);
        const std::string mapped = root + CSU_CURRENT_DIR;
        std::filesystem::create_directory_symlink(root + kLists,
                                                  mapped.substr(0, mapped.size() - 1));
        fake_set_user(1);
        fake_fs_set_root(root.c_str());
        fake_fs_set_read_cap(0);
        // The fakes count for the whole run; a test answers only for what it left itself.
        openFilesBefore = fake_fs_open_files();
        heapBlocksBefore = fake_heap_blocks();
    }

    ~ConsoleFiles()
    {
        fake_fs_set_read_cap(0);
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
        return fake_fs_open_files() == openFilesBefore && fake_heap_blocks() == heapBlocksBefore;
    }

    std::string root;
    int openFilesBefore;
    int heapBlocksBefore;
};
