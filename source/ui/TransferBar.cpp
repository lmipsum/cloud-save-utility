// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/TransferBar.h"

#include "log/DebugLog.h"
#include "ui/SyncDialog.h"

#include <algorithm>

namespace
{
// The points of a full bar.
const unsigned int kFullPoints = 100;
// The whole points the bar shows for the file moving now.
unsigned int shownPoints = 0;
// The dialog the bar is on; curl's progress callback gets no data of its own (HttpClient).
SyncDialog *barDialog = nullptr;

/**
 * Moves the bar on when the file moved at least a percent further since it last did.
 * @param direction "UP" or "DOWN", for the debug log
 * @param now the bytes moved so far
 * @param total the file's bytes
 */
void ShowProgress(const char *direction, curl_off_t now, curl_off_t total)
{
    const unsigned int percent =
        std::min(kFullPoints, static_cast<unsigned int>(static_cast<double>(now) /
                                                        static_cast<double>(total) * kFullPoints));
    if (percent > shownPoints)
    {
        barDialog->AdvanceFileBar(percent - shownPoints);
        debugPrintf("%s: %lld of %lld\r\n", direction, static_cast<long long>(now),
                    static_cast<long long>(total));
        shownPoints = percent;
    }
}

/** curl's progress callback; a file moves one way, so only one of the totals is set. */
int ReportProgress(void *, curl_off_t downTotal, curl_off_t downNow, curl_off_t upTotal,
                   curl_off_t upNow)
{
    if (downTotal > 0)
    {
        ShowProgress("DOWN", downNow, downTotal);
    }
    if (upTotal > 0)
    {
        ShowProgress("UP", upNow, upTotal);
    }
    return 0;
}

/** Empties the bar for a file that starts to move; its text stays the save's. */
void BeginTransfer()
{
    shownPoints = 0;
    barDialog->ResetFileBar();
}

/** Fills the bar for a file that moved in one go. */
void EndTransfer()
{
    barDialog->AdvanceFileBar(kFullPoints - shownPoints);
    shownPoints = kFullPoints;
}
} // namespace

TransferDisplay MakeTransferBar(SyncDialog &dialog)
{
    barDialog = &dialog;
    return TransferDisplay{BeginTransfer, ReportProgress, EndTransfer};
}
