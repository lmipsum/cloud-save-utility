// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * A row's script, as the proxy runs it when webMAN MOD does not: the webMAN commands the app's
 * scripts use (XmbScriptText in source/xmb/XmbScripts.cpp), on the files the app and the launcher
 * agree on, and nothing else.
 */

#ifndef XMB_SCRIPT_H
#define XMB_SCRIPT_H

#include <stddef.h>

/** What a row's action starts with, before its script's path; webMAN's proxy gets the same. */
#define XMB_SCRIPT_ACTION_PREFIX "/play.ps3"

/** What a script does to the files it names; each returns nonzero when done. */
struct xmb_script_files
{
    /** "del": the file goes, if it is there. */
    int (*remove)(const char *path);
    /** "log": the text and a line end go at the end of the file. */
    int (*append_line)(const char *path, const char *text);
};

/**
 * The script a row's action names, if it is one of the app's: a script file in their folder.
 * @param action the XMB's module_action
 * @return the script's path inside the action; NULL for any other action
 */
const char *xmb_script_path(const char *action);

/**
 * Runs a script line by line: "del <file>", "logfile <file>" (where "log" writes from then on)
 * and "log <text>". It stops at the first line it does not know or whose file is not one the app
 * and the launcher agree on, as a script that is not the app's could do anything there.
 * @param script the script's text, NUL-ended
 * @param files what the commands do to the files
 * @return nonzero when every line was run
 */
int xmb_script_run(const char *script, const struct xmb_script_files *files);

#endif
