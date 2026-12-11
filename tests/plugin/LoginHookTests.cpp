// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The login hook's rules on the PC: which firmware's LoginXMB is there, and whether its code is as
 * traced, read from a VSH memory of the test's.
 */
#include "../Check.h"

extern "C"
{
#include "login_hook_rule.h"
#include "login_xmb.h"
}

#include <cstdint>
#include <map>

namespace
{
/** The VSH's memory the rules read: the words a test put there, 0 elsewhere. */
std::map<std::uint32_t, std::uint32_t> vshMemory;

std::uint32_t ReadWord(std::uint32_t address)
{
    const auto word = vshMemory.find(address);
    return word == vshMemory.end() ? 0 : word->second;
}

/**
 * Puts a firmware's LoginXMB in the memory as traced: its descriptor and its first words, the
 * flag's load with the low half of the flag's address.
 */
void PutLoginXmb(std::uint32_t toc, std::uint32_t underWay)
{
    vshMemory.clear();
    vshMemory[LOGIN_XMB_DESCRIPTOR] = LOGIN_XMB_CODE;
    vshMemory[LOGIN_XMB_DESCRIPTOR + 4] = toc;
    const std::uint32_t code[] = {0x3d200071u,
                                  0x7c0802a6u,
                                  0xf821ff71u,
                                  0xf80100a0u,
                                  0xfbe10088u,
                                  0x7c7f1b78u,
                                  0x80090000u | (underWay & 0xffffu)};
    for (std::uint32_t i = 0; i < sizeof code / sizeof code[0]; ++i)
    {
        vshMemory[LOGIN_XMB_CODE + 4 * i] = code[i];
    }
}

const std::uint32_t kToc482 = 0x6F5550u;
const std::uint32_t kUnderWay482 = 0x710C98u;
const std::uint32_t kToc488 = 0x6F5558u;
const std::uint32_t kUnderWay488 = 0x710F48u;
} // namespace

TEST(TheLoginHookKnowsTheTracedFirmwaresByLoginXmbsToc)
{
    PutLoginXmb(kToc482, kUnderWay482);
    const login_firmware *firmware = login_hook_firmware(ReadWord);
    CHECK(firmware != nullptr && firmware->under_way == kUnderWay482);
    CHECK(login_hook_traced(ReadWord));
    PutLoginXmb(kToc488, kUnderWay488);
    firmware = login_hook_firmware(ReadWord);
    CHECK(firmware != nullptr && firmware->under_way == kUnderWay488);
    CHECK(login_hook_traced(ReadWord));
}

TEST(TheLoginHookLeavesAnUnknownFirmwareAlone)
{
    PutLoginXmb(0x6F6000u, kUnderWay488);
    CHECK(login_hook_firmware(ReadWord) == nullptr);
    CHECK(!login_hook_traced(ReadWord));
}

TEST(TheLoginHookLeavesLoginXmbAloneWhenItsCodeIsNotAsTraced)
{
    // Another firmware's flag in the load.
    PutLoginXmb(kToc488, kUnderWay482);
    CHECK(!login_hook_traced(ReadWord));
    // A word of the code changed.
    PutLoginXmb(kToc488, kUnderWay488);
    vshMemory[LOGIN_XMB_CODE + 8] = 0;
    CHECK(!login_hook_traced(ReadWord));
    // The descriptor points elsewhere, as when another plugin hooked it.
    PutLoginXmb(kToc488, kUnderWay488);
    vshMemory[LOGIN_XMB_DESCRIPTOR] = LOGIN_XMB_CODE + 0x100;
    CHECK(!login_hook_traced(ReadWord));
}
