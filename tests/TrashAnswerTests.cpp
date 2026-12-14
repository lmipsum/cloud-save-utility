// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"

#include "drive/TrashAnswer.h"
#include "net/HttpStatus.h"

TEST(DriveTrashAnswerNotFoundIsAFileOutOfTheCloudAndOnlyThere)
{
    CHECK(TrashLeftFileOut(200) && TrashLeftFileOut(204));
    // Deleted for good since the app listed it: out of the cloud all the same.
    CHECK(TrashLeftFileOut(kHttpNotFound));
    CHECK(!TrashLeftFileOut(403) && !TrashLeftFileOut(500) && !TrashLeftFileOut(-1));
    // To any other request, not found is no success.
    CHECK(!HttpSucceeded(kHttpNotFound) && HttpSucceeded(200) && !HttpSucceeded(301));
}
