// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <sysutil/save.h>

#include <map>
#include <string>
#include <vector>

/**
 * The system's save API as the tests' sysSaveAutoLoad2() and sysSaveAutoSave2() run it, for one
 * save: each call hands the save's file list to the status callback, then takes the file
 * callback's steps one by one until it is done, as the system does.
 */
struct FakeSaveApi
{
    /** A file of the save: its content and how the system keeps it. */
    struct File
    {
        std::string content;
        sysSaveFileType type;
    };

    /** Whether the save is there. */
    bool exists = false;
    /** Whether the system finds the save broken: a load fails as corrupted. */
    bool broken = false;
    /** The save's files by name. */
    std::map<std::string, File> files;
    /** Every step the file callback took, in turn: "write NAME", "delete NAME", "read NAME". */
    std::vector<std::string> steps;
    /** Whether the last store made the save anew, deleting what it had. */
    bool recreated = false;
    /** The title the last store set. */
    std::string title;

    /** Starts anew: no save, no steps. */
    void Reset();
};

/** The save the tests' save API works on. */
extern FakeSaveApi fakeSaveApi;
