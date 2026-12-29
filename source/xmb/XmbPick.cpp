// SPDX-License-Identifier: GPL-3.0-or-later
#include "xmb/XmbPick.h"

#include "sync/GameName.h"
#include "sync/SaveScanner.h"
#include "ui/CloudSaveText.h"
#include "xmb/XmbLists.h"

#include "cloud_storage_name.h"
#include "console_names.h"
#include "csu_paths.h"
#include "save_folder_name.h"

#include <algorithm>
#include <functional>
#include <sstream>
#include <string_view>

namespace
{
/** Whether an action starts with a prefix, and the rest of it then. */
bool TakePrefix(const std::string &action, const char *prefix, std::string &rest)
{
    const std::string_view start(prefix);
    if (!action.starts_with(start))
    {
        return false;
    }
    rest = action.substr(start.size());
    return !rest.empty();
}

/** Whether a text is exactly a number of the digits 0 to 9. */
bool IsDigits(const std::string &text, std::size_t count)
{
    return text.size() == count &&
           std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
}

// Where a copy goes, by its first line's digits.
const std::size_t kUserDigits = 8;
const std::size_t kUsbDigits = 3;

// The Saved Data Utility's words for a copy and a delete: those of explore_plugin_full.rco and
// ps3_savedata_plugin.rco where they have them (msg_copying, msg_deleting, msg_error_del,
// msg_error_savedata_cannot_copy, msg_error_same_savedata_cannot_copy,
// msg_same_savedata_overwrite_ask), else in English in the same style.
const char kCopying[] = "Copying...\nPlease wait.";
const char kDeleting[] = "Deleting...\nPlease wait.";
const char kCancelQuestion[] = "Do you want to cancel the copy operation?";
const char kCopyError[] = "An error occurred during the copy operation.";
const char kUsbFull[] = "There is not enough free space on the USB device.";
const char kNotAllowed[] = "Copying of this saved data is not allowed.";
const char kSameName[] = "The data cannot be saved. There is saved data with the same name at the "
                         "save destination.";
// What the Saved Data Utility asks as its copy finds the save at the destination already, when the
// XMB did not ask it before (its copy's question kind 1, ps3_savedata_plugin 0x843c).
const char kReplaceQuestion[] =
    "There is saved data with the same name at the save destination.\nDo you want to overwrite it?";
const unsigned int kFullBar = 100;

/**
 * Whether the user asked to stop the copy and, asked with the system's question, meant it; a No
 * goes on with the bar as it was. The question comes between saves: one half copied would be lost.
 */
bool StopAsked(BarDisplay &display)
{
    if (!display.Cancelled())
    {
        return false;
    }
    // No answer comes when the app is closing, which stops the copy too.
    if (display.AskToStop(kCancelQuestion) == Answer::No)
    {
        display.Resume();
        return false;
    }
    return true;
}

/**
 * Fills the bar to the share of the saves done.
 * @param shown how far it is filled, which it is then
 */
void FillBar(BarDisplay &display, std::size_t done, std::size_t total, unsigned int &shown)
{
    const unsigned int filled = static_cast<unsigned int>(done * kFullBar / total);
    display.AdvanceBar(filled - shown);
    shown = filled;
}

/**
 * The refusal of a save, with the save named: a copy of several goes on after it.
 * @param title the save's game's title; empty when not known
 * @param reason the system's words for why
 */
std::string Refusal(const std::string &name, const std::string &title, const char *reason)
{
    const std::string head = GameLabel(TitleId(name), title) + ":\n";
    return FitInDialog(head, name, std::string("\n\n") + reason);
}

/** The refusal of a save in the cloud, named with its game's title there. */
std::string Refusal(const SaveBrowser &browser, const std::string &name, const char *reason)
{
    return Refusal(name, browser.Save(name).texts.title, reason);
}

/**
 * Ends a copy or a delete of several saves at an error, as the Saved Data Utility ends one: the
 * error in place of the bar, then nothing more said.
 */
Notice EndWithError(BarDisplay &display, const char *error)
{
    display.ShowBarError(error);
    display.Close();
    return Result(std::string());
}

/** Tells a caller that asks whether the XMB's lists need an update. */
void SetChanged(bool *changed, bool value)
{
    if (changed != nullptr)
    {
        *changed = value;
    }
}

/**
 * Whether the user chose on the XMB to replace the destination's save of a name.
 * @param overwrites the saves the user chose so for
 * @param name the save
 * @return whether the user did
 */
bool ChosenToReplace(const std::vector<std::string> &overwrites, const std::string &name)
{
    return std::find(overwrites.begin(), overwrites.end(), name) != overwrites.end();
}

/**
 * Asks, as the system's copy asks as it finds a save at the destination, whether to replace it;
 * the bar then shows again.
 * @param display shows the question, then the bar
 * @return whether the user said Yes
 */
bool ReplaceAsked(BarDisplay &display)
{
    const bool yes = display.AskToReplace(kReplaceQuestion) == Answer::Yes;
    display.Resume();
    return yes;
}

/**
 * Whether a save may replace the cloud's save of its name: there is none, the user chose so in the
 * XMB, or, asked then as the system's copy asks, says Yes. The XMB asks of the saves the cloud had
 * as its lists were written; the cloud may have got the save since: a save in the cloud is never
 * replaced unless the user was asked of it.
 * @param browser the saves in the cloud, listed already
 * @param name the save
 * @param overwrites the saves the user chose on the XMB to replace the cloud's save of
 * @param display shows the question
 * @return whether the save may go to the cloud
 */
bool ConfirmReplace(const SaveBrowser &browser, const std::string &name,
                    const std::vector<std::string> &overwrites, BarDisplay &display)
{
    return !browser.Has(name) || ChosenToReplace(overwrites, name) || ReplaceAsked(display);
}

/**
 * Copies a save from the cloud into a place. A save folder of its name there is replaced when the
 * user chose so on the XMB; where the place takes that and the XMB did not ask, as the folder
 * was made since, the user is asked then, as the system's copy asks, and No keeps it (Exists).
 * @param browser the saves in the cloud, listed already
 * @param name the save
 * @param overwrites the saves the user chose on the XMB to replace the place's save of
 * @param place where it goes
 * @param display shows the question
 * @return what came of it
 */
Copied CopyAsked(SaveBrowser &browser, const std::string &name,
                 const std::vector<std::string> &overwrites, const CopyPlace &place,
                 BarDisplay &display)
{
    const Copied copied = browser.Copy(name, place,
                                       ChosenToReplace(overwrites, name) ? ExistingSave::Replace
                                                                         : ExistingSave::Keep);
    if (copied == Copied::Exists && browser.Replaces(place) && ReplaceAsked(display))
    {
        return browser.Copy(name, place, ExistingSave::Replace);
    }
    return copied;
}
} // namespace

bool ReadXmbBatch(const std::string &action, const std::string &user, XmbBatch &batch)
{
    std::vector<std::string> lines;
    std::istringstream text(action);
    for (std::string line; std::getline(text, line, '\n');)
    {
        lines.push_back(line);
    }
    if (lines.size() < 2)
    {
        return false;
    }
    XmbBatch read{XmbBatchAction::Delete, std::string(), {}, {}};
    if (TakePrefix(lines[0], xmbCopyToUser, read.destination) &&
        IsDigits(read.destination, kUserDigits))
    {
        read.action = XmbBatchAction::CopyToUser;
    }
    else if (TakePrefix(lines[0], xmbCopyToUsb, read.destination) &&
             IsDigits(read.destination, kUsbDigits))
    {
        read.action = XmbBatchAction::CopyToUsb;
    }
    else if (lines[0] == xmbUploadSaves ||
             (TakePrefix(lines[0], xmbUploadFromUsb, read.destination) &&
              IsDigits(read.destination, kUsbDigits)))
    {
        read.action = XmbBatchAction::Upload;
    }
    else if (lines[0] != xmbDeleteSaves)
    {
        return false;
    }
    // The Saved Data Utility replaces a save in the cloud, the logged-in user's saved data or on a
    // USB device; never another user's, and a delete replaces nothing.
    const bool replaces = read.action == XmbBatchAction::Upload ||
                          read.action == XmbBatchAction::CopyToUsb ||
                          CopiesToOwnSavedata(read, user);
    for (auto line = lines.begin() + 1; line != lines.end(); ++line)
    {
        const bool overwrite = !line->empty() && (*line)[0] == xmbOverwriteMark;
        const std::string name = overwrite ? line->substr(1) : *line;
        if ((overwrite && !replaces) || !save_folder_name_valid(name.data(), name.size()) ||
            save_folder_is_app_save(name.data(), name.size()) ||
            std::find(read.names.begin(), read.names.end(), name) != read.names.end())
        {
            return false;
        }
        read.names.push_back(name);
        if (overwrite)
        {
            read.overwrites.push_back(name);
        }
    }
    batch = read;
    return true;
}

std::string MakeCopySavedata(LocalStorage &storage, const XmbBatch &batch)
{
    FileStatus root;
    if (batch.action == XmbBatchAction::CopyToUser)
    {
        if (!storage.Status(CSU_USER_HOME_DIR + batch.destination, root))
        {
            return std::string();
        }
        const std::string savedata = SavedataDirectory(batch.destination);
        storage.MakeDirectory(savedata);
        return savedata;
    }
    const std::string device = CONSOLE_USB_DEVICE_PREFIX + batch.destination;
    if (batch.action != XmbBatchAction::CopyToUsb || !storage.Status(device, root))
    {
        return std::string();
    }
    // PS3/SAVEDATA, as the system makes it on a USB device it copies saves to.
    const std::string savedata = device + usbSavedataDirectory;
    storage.MakeDirectory(savedata.substr(0, savedata.rfind('/')));
    storage.MakeDirectory(savedata);
    return savedata;
}

bool CopiesToOwnSavedata(const XmbBatch &batch, const std::string &user)
{
    return batch.action == XmbBatchAction::CopyToUser && batch.destination == user;
}

Notice CopyXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                    const std::vector<std::string> &overwrites, const CopyPlace &place,
                    const std::string &where, BarDisplay &display, bool *copied)
{
    SetChanged(copied, false);
    display.OpenBar(kCopying);
    unsigned int shown = 0;
    std::size_t done = 0;
    for (std::size_t turn = 0; turn < names.size(); ++turn)
    {
        if (StopAsked(display))
        {
            display.Close();
            return Result(std::string());
        }
        const std::string &name = names[turn];
        // The XMB lists what the cloud had when the app last ran; a save gone since is an error.
        const Copied result = place.savedata.empty() || !browser.Has(name)
                                  ? Copied::Failed
                                  : CopyAsked(browser, name, overwrites, place, display);
        switch (result)
        {
        case Copied::Done:
            ++done;
            SetChanged(copied, true);
            break;
        case Copied::Exists:
            // A place that takes a save over its own keeps it only on the user's No: nothing to
            // tell.
            if (!browser.Replaces(place))
            {
                display.ShowBarError(Refusal(browser, name, kSameName));
            }
            break;
        case Copied::NotAllowed:
            display.ShowBarError(Refusal(browser, name, kNotAllowed));
            break;
        case Copied::NoRoom:
            return EndWithError(display, kUsbFull);
        case Copied::Failed:
            return EndWithError(display, kCopyError);
        }
        FillBar(display, turn + 1, names.size(), shown);
    }
    display.Close();
    // As the system ends a copy whose every save was refused: at the list, with nothing more said.
    return Result(done > 0 ? SaveCount(done) + " copied to " + where + "." : std::string());
}

std::string UploadSource(const XmbBatch &batch)
{
    return batch.destination.empty() ? std::string() : UsbSavedataDirectory(batch.destination);
}

Notice UploadXmbSaves(SaveBrowser &browser, const std::string &source,
                      const std::vector<std::string> &names,
                      const std::vector<std::string> &overwrites, BarDisplay &display,
                      bool *uploaded)
{
    SetChanged(uploaded, false);
    display.OpenBar(kCopying);
    unsigned int shown = 0;
    std::size_t ended = 0;
    std::size_t stored = 0;
    // Each save's questions and refusals come in turn before anything is sent; the saves queued
    // then go to the cloud together.
    bool stopped = false;
    bool notQueued = false;
    bool failed = false;
    const std::function<void(bool)> finished = [&](bool went)
    {
        if (!went)
        {
            failed = true;
            return;
        }
        ++stored;
        SetChanged(uploaded, true);
        FillBar(display, ++ended, names.size(), shown);
    };
    for (const std::string &name : names)
    {
        stopped = StopAsked(display);
        if (stopped)
        {
            break;
        }
        if (!ConfirmReplace(browser, name, overwrites, display))
        {
            FillBar(display, ++ended, names.size(), shown);
            continue;
        }
        const bool own = source.empty();
        const UploadQueued queued = own ? browser.QueueUpload(name, finished)
                                        : browser.QueueUploadFrom(source, name, finished);
        // One gone from the console, or of another folder than the saves queued before.
        if (queued == UploadQueued::Missing || queued == UploadQueued::OtherFolder)
        {
            notQueued = true;
            break;
        }
        if (queued == UploadQueued::NotAllowed)
        {
            const std::string title =
                own ? browser.LocalTitle(name) : browser.TitleIn(source, name);
            display.ShowBarError(Refusal(name, title, kNotAllowed));
            FillBar(display, ++ended, names.size(), shown);
        }
    }
    // The saves before a stop or a save gone from the console go all the same, as they would have
    // gone one by one. A stop asked for while they go, or a failure, lets those under way finish
    // and drops the rest.
    const bool stoppedBefore = stopped;
    browser.RunQueue([&] { return failed || (!stoppedBefore && (stopped = StopAsked(display))); });
    if (stopped)
    {
        display.Close();
        return Result(std::string());
    }
    if (notQueued || failed)
    {
        return EndWithError(display, kCopyError);
    }
    display.Close();
    return Result(stored > 0 ? SaveCount(stored) + " copied to " CLOUD_STORAGE_NAME "."
                             : std::string());
}

Notice DeleteXmbSaves(SaveBrowser &browser, const std::vector<std::string> &names,
                      BarDisplay &display, bool *changed)
{
    SetChanged(changed, false);
    display.OpenBar(kDeleting);
    unsigned int shown = 0;
    std::size_t ended = 0;
    std::size_t deleted = 0;
    // The saves the console has, which stay in the cloud.
    std::vector<std::string> kept;
    bool stopped = false;
    bool failed = false;
    const std::function<void(bool)> finished = [&](bool trashed)
    {
        // As the Saved Data Utility's: the first error ends the delete where it is.
        if (!trashed)
        {
            failed = true;
            return;
        }
        ++deleted;
        SetChanged(changed, true);
        FillBar(display, ++ended, names.size(), shown);
    };
    // Each save the cloud's trash need not take is done in turn; the rest go together.
    for (const std::string &name : names)
    {
        // As the Saved Data Utility's cancel: no question, as a copy has; the saves in hand are
        // deleted whole, and the delete ends with nothing more said.
        stopped = display.Cancelled();
        if (stopped)
        {
            break;
        }
        // The XMB lists what the cloud had when the app last ran; a save gone since is deleted
        // already, and the lists are to show it gone.
        if (!browser.Has(name))
        {
            SetChanged(changed, true);
        }
        // The browser keeps a save the console has too, gone from the cloud or not.
        switch (browser.QueueRemove(name, finished))
        {
        case RemoveQueued::Queued:
            continue;
        case RemoveQueued::Removed:
            ++deleted;
            SetChanged(changed, true);
            break;
        case RemoveQueued::OnConsole:
            kept.push_back(name);
            break;
        }
        FillBar(display, ++ended, names.size(), shown);
    }
    const bool stoppedBefore = stopped;
    browser.RunQueue([&] { return failed || (!stoppedBefore && (stopped = display.Cancelled())); });
    if (stopped)
    {
        display.Close();
        return Result(std::string());
    }
    if (failed)
    {
        return EndWithError(display, xmbDeleteError);
    }
    display.Close();
    const std::string result =
        deleted > 0 ? SaveCount(deleted) + " deleted from Cloud Storage." : std::string();
    // The saves kept are named one by one, which only a dialog has room for.
    return kept.empty() ? Result(result) : Problem(KeptOnConsoleText(result, kept));
}
