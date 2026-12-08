// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Stubs.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

// The app's lists and the plugins' state files, as the console has them.
constexpr char kLists[] = "/dev_hdd0/xmlhost/game_plugin/";
constexpr char kRows[] = "/dev_hdd0/xmlhost/game_plugin/csu_rows.txt";
constexpr char kTmp[] = "/dev_hdd0/tmp";

/** A folder of the PC's that the console paths are in, for one test. */
struct ConsoleFiles
{
    ConsoleFiles()
    {
        char pattern[] = "/tmp/csu-plugin-XXXXXX";
        root = mkdtemp(pattern);
        std::filesystem::create_directories(root + kLists);
        std::filesystem::create_directories(root + kTmp);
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
