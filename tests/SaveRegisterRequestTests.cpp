// SPDX-License-Identifier: GPL-3.0-or-later
#include "Check.h"
#include "SyncFixtures.h"
#include "TestConsole.h"

#include "launcher/SaveRegisterRequest.h"
#include "csu_paths.h"

#include <string>

TEST(RegisterRequestAddsALinePerFolder)
{
    TestConsole console;
    console.MakeDirectories(CSU_TMP_ROOT);
    const std::string requestFile = CSU_REGISTER_REQUEST;
    SaveRegisterRequest request(console, requestFile);
    request.Register(kSave);
    request.Register(std::string(kSavedata) + "/BLUS00002-AUTO");
    CHECK_EQUAL(std::string(kSave) + "\n" + kSavedata + "/BLUS00002-AUTO\n",
                console.Content(requestFile));
}
