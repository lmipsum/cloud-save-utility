// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sync/SyncDisplay.h"
#include "ui/CancelHint.h"

#include <atomic>
#include <string>

/**
 * What the app tells and asks the user, in the system's message dialog: two progress bars, or one
 * for a copy, and in their place a question, a message or an error when one comes. The system
 * reports the buttons on the main thread, while it runs its callbacks, and the main thread closes
 * the dialog when the app ends; everything else is for the app thread.
 *
 * The system's dialog only ever calls the back button "Back"; the one bar of a copy or a delete
 * asks for the Saved Data Utility's "Cancel" each time it shows.
 */
class SyncDialog : public SyncDisplay, public BarDisplay
{
  public:
    /**
     * @param quit set when the app is closing, which ends any wait for the user
     * @param cancelHint who gives the one bar the back button's "Cancel"
     */
    SyncDialog(const std::atomic<int> &quit, CancelHint &cancelHint);
    SyncDialog(const SyncDialog &) = delete;
    SyncDialog &operator=(const SyncDialog &) = delete;

    /**
     * Readies the progress bars for a new task, which the user has not stopped yet; until the task
     * first changes them, the system's "Please wait..." shows in their place.
     */
    void Open();
    /** Takes the dialog away. */
    void Close() override;
    /**
     * Empties the sync's lower bar, the one for the file that moves; nothing for a dialog of one
     * bar, which has no lower bar (RPCS3 refuses a call on it with CELL_MSGDIALOG_ERROR_PARAM).
     * Unlike Reset(), it never brings the bars back in place of a question or a message.
     */
    void ResetFileBar();
    /**
     * Fills the sync's lower bar on by points, as ResetFileBar() empties it.
     * @param points how much further, out of 100
     */
    void AdvanceFileBar(unsigned int points);
    /** Shows an error in place of the progress bars and waits until the user closes it. */
    void ShowError(const std::string &message);
    /** Shows a message and waits until the user closes it. */
    void ShowInfo(const std::string &message);
    /**
     * Shows a message that stays while the app waits, until the user closes it with the back
     * button or Close() takes it away.
     * @return false when the app closes before it can be shown
     */
    bool ShowWaiting(const std::string &message);
    /** Whether the user has closed the message ShowWaiting() shows. */
    bool WaitingClosed() const;
    /**
     * Shows the system's "Please wait...", which nothing but the app closes, until the next dialog
     * takes its place. Shown already, it stays as it is; once the app closes, it does not show.
     */
    void ShowPleaseWait();

    /** Brings the progress bars back first when a question or an error took their place. */
    void SetText(ProgressBar bar, const std::string &text) override;
    void Reset(ProgressBar bar) override;
    void Advance(ProgressBar bar, unsigned int points) override;
    bool Cancelled() const override;
    Answer Ask(const std::string &question) override;

    void OpenBar(const std::string &message) override;
    Answer AskToStop(const std::string &question) override;
    Answer AskToReplace(const std::string &question) override;
    void ShowBarError(const std::string &message) override;
    void AdvanceBar(unsigned int points) override;
    void Resume() override;

  private:
    /**
     * Asks a yes-or-no question in place of the progress bars.
     * @param type the question's msgType, which says which answer is focused
     */
    Answer AskWith(int type, const std::string &question);
    /**
     * Readies a new task's progress dialog, with its bars empty; the user has not stopped it yet.
     * @param type the dialog's msgType, which says how many bars it has
     * @param message what it says above them
     */
    void PrepareProgress(int type, const std::string &message);
    /**
     * Shows the progress dialog in place of a "Please wait...", unless it is shown, with its bars
     * filled as they were.
     */
    void ShowProgress();
    /**
     * Opens a dialog once the system lets it, which it does not while the last one is closing.
     * @param type the dialog's msgType
     * @param text what it says
     * @return false when the app closes first
     */
    bool OpenWhenFree(int type, const std::string &text);
    /**
     * Shows a message in place of what is shown and waits until the user closes it.
     * @param type the message's msgType, which says which buttons close it
     */
    void ShowNotice(int type, const std::string &message);
    /**
     * Waits until a button closes the question or error.
     * @return the button; MSG_DIALOG_BTN_NONE when the app closes first
     */
    int WaitForButton();

    /** Whether the task's progress dialog is a copy's or a delete's one bar. */
    bool ShowsOneBar() const;
    /** Whether the task's progress dialog is the sync's two bars. */
    bool ShowsTwoBars() const;
    /**
     * Empties a bar, on the dialog when it is shown, else in the points it comes back with.
     * @param bar the bar
     */
    void EmptyBar(ProgressBar bar);
    /**
     * Fills a bar on, on the dialog when it is shown, else in the points it comes back with.
     * @param bar the bar
     * @param points how much further, of its 100
     */
    void FillBar(ProgressBar bar, unsigned int points);

    const std::atomic<int> &m_quit;
    CancelHint &m_cancelHint;
    /** Set when the user closes the progress bars, which stops the sync. */
    std::atomic<bool> m_cancelled;
    /** The button that closed the last question or message. */
    std::atomic<int> m_button;
    std::atomic<bool> m_progressShown;
    /** Whether the "Please wait..." ShowPleaseWait() shows is the dialog shown. */
    std::atomic<bool> m_pleaseWaitShown;
    /** The progress dialog of the task: its msgType and message. */
    int m_progressType;
    std::string m_progressMessage;
    /** How full each bar is, as a dialog shown again starts empty. */
    unsigned int m_barPoints[2];
};
