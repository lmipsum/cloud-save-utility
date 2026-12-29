// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/LocalStorage.h"
#include "sync/SaveBrowser.h"
#include "sync/SyncDisplay.h"
#include "ui/Notice.h"

#include <string>
#include <vector>

/** The system's words for a delete that went wrong (ps3_savedata_plugin.rco msg_error_del). */
const char xmbDeleteError[] = "An error occurred during the delete operation.";

/**
 * @name What the plugin's pages ask of saves, as plugin/menu/source/app_action.h writes it
 * One of these first lines, then a save's name a line. A copy's first line ends in where the saves
 * go: a user's 8 digits or a USB device's 3. A delete comes once the user confirmed it there, of
 * one save, of a game folder's saves or of those picked in Delete Multiple. An upload names saves
 * of the console the user picked there, to go to the cloud: the logged-in user's own, or with its
 * first line ending in a USB device's 3 digits that device's. A name marked with xmbOverwriteMark
 * is one whose save of the same name at the destination the user chose to replace on the conflict
 * page or the overwrite question: in the cloud, the logged-in user's saved data or a USB device.
 * @{
 */
const char xmbCopyToUser[] = "copy:user:";
const char xmbCopyToUsb[] = "copy:usb:";
const char xmbDeleteSaves[] = "delete";
const char xmbUploadSaves[] = "upload";
const char xmbUploadFromUsb[] = "upload:usb:";
const char xmbOverwriteMark = '+';
/** @} */

/** What the XMB asks of saves, as the plugin's pages leave it. */
enum class XmbBatchAction
{
    /** Saves in the cloud go to a user of this PS3. */
    CopyToUser,
    /** Saves in the cloud go to a USB device. */
    CopyToUsb,
    /** Saves in the cloud go to the Drive trash. */
    Delete,
    /** Saves of the console go to the cloud: the logged-in user's own, or a USB device's. */
    Upload,
};

/** Saves in the cloud, or the console's to go there, one or several, and what to do with them. */
struct XmbBatch
{
    XmbBatchAction action;
    /**
     * Where a copy goes: a user's 8 digits, or a USB device's 3; for an upload the USB device's 3
     * its saves come from, empty for the user's own; empty for a delete.
     */
    std::string destination;
    /** The save folders' names, in the order the user's list has them; never empty. */
    std::vector<std::string> names;
    /** Of the names, those the user chose on the XMB to replace the destination's save of. */
    std::vector<std::string> overwrites;
};

/**
 * Reads an action for saves as the action file holds it. Anything else is refused whole,
 * so that nothing but a save folder is ever acted on: a first line of another form,
 * no name, a name that a save folder cannot have, such as one with a path in it, the app's own
 * save (save_folder_is_app_save()), a name twice, or the mark of a save to replace
 * (xmbOverwriteMark) in a delete or a copy to another user, whose saves the Saved Data Utility
 * never replaces.
 * @param action the action file's content
 * @param user the logged-in user's 8 digits
 * @param batch receives the action
 * @return false when the action is not one for saves, or is refused
 */
bool ReadXmbBatch(const std::string &action, const std::string &user, XmbBatch &batch);

/**
 * Where a copy's saves go: the user's savedata, or the USB device's PS3/SAVEDATA, made when it is
 * not there yet.
 * @param storage the console's disks
 * @param batch a copy
 * @return the directory; empty when the user or the device is not there
 */
std::string MakeCopySavedata(LocalStorage &storage, const XmbBatch &batch);

/**
 * Whether a copy goes to the logged-in user's own savedata.
 * @param batch the action
 * @param user the logged-in user's 8 digits
 * @return whether it does
 */
bool CopiesToOwnSavedata(const XmbBatch &batch, const std::string &user);

/**
 * Copies saves from the cloud as the Saved Data Utility copies several: one progress bar under
 * the system's "Copying... Please wait.", which the back button asks to stop with the system's
 * question; a save that is refused is told and the rest go on, while an error, or a USB device that
 * is full, stops the copy where it is. Where the place takes that (SaveBrowser::Replaces()), a save
 * replaces the save folder of its name when the user chose so on the XMB, or says Yes to the
 * system's question asked in place of the bar for a folder made since; elsewhere such a save is
 * refused.
 * @param browser the saves in the cloud, listed already
 * @param names the saves, in turn
 * @param overwrites those of them the user chose to replace the place's save of
 * @param place where they go; an empty savedata is a place that is not there
 * @param where the place as the notice names it, such as "the USB device"
 * @param display what the user sees of it
 * @param copied receives whether a save was copied; may be null
 * @return how many saves were copied where, such as "2 saves copied to the USB device.", once
 *         every save had its turn and one was copied; empty when none was, or a dialog told how
 *         it ended
 */
Notice CopyXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                    const std::vector<std::string> &overwrites, const CopyPlace &place,
                    const std::string &where, BarDisplay &display, bool *copied = nullptr);

/**
 * The savedata folder an upload's saves come from.
 * @return a USB device's PS3/SAVEDATA; empty for the logged-in user's own saves
 */
std::string UploadSource(const XmbBatch &batch);

/**
 * Copies saves of the console to the cloud, as the user picked them on the XMB, as CopyXmbSaves()
 * copies the other way: one bar under the system's "Copying... Please wait.", the same question on
 * the back button, a copy-protected save refused and the rest going on, and an error, a save gone
 * from the console among them, stopping the copy where it is. A save the cloud has under the name
 * replaces it when the user chose so on the conflict page, or says Yes to the system's question
 * asked in place of the bar; else it is left out. The questions and refusals come save by save
 * first; the saves then go to the cloud together, those under way finishing at a stop or an
 * error.
 * @param browser the saves in the cloud, listed already
 * @param source where the saves are (UploadSource()): empty for the logged-in user's own
 * @param names the saves, in turn
 * @param overwrites those of them the user chose to replace the cloud's save of
 * @param display what the user sees of it
 * @param uploaded receives whether a save went to the cloud; may be null
 * @return how many saves went, such as "4 saves copied to Cloud Storage.", once every save had
 *         its turn and one went; empty when none did, or a dialog told how it ended
 */
Notice UploadXmbSaves(SaveBrowser &browser, const std::string &source,
                      const std::vector<std::string> &names,
                      const std::vector<std::string> &overwrites, BarDisplay &display,
                      bool *uploaded = nullptr);

/**
 * Moves saves to the Drive trash, as the user confirmed on the XMB for one save, a game folder's
 * or those picked in Delete Multiple, under the system's "Deleting... Please wait." and its bar; a
 * save the console has too is kept, as the next sync would upload it again, and one the cloud no
 * longer has counts as deleted unless the console has it. The back button stops it after the saves
 * in hand, without a question, and an error stops it at once with the system's error, as the Saved
 * Data Utility's does. The saves the trash takes go there together.
 * @param browser the saves in the cloud, listed already
 * @param names the saves
 * @param display what the user sees of it
 * @param changed receives whether a save left the cloud, or had left it already, which the XMB's
 *        lists then show; may be null
 * @return how many saves went, such as "5 saves deleted from Cloud Storage."; a problem when the
 *         console has some of them, which names them after that count (KeptOnConsoleText());
 *         empty when the user stopped it or an error ended it, which says nothing of the saves
 *         kept, as the Saved Data Utility says nothing more at either
 */
Notice DeleteXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                      BarDisplay &display, bool *changed = nullptr);
