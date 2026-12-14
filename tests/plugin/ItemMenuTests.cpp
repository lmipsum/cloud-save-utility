// SPDX-License-Identifier: GPL-3.0-or-later
/**
 * @file
 * The claim that lets only one context, the launcher's thread or paf's job, open the save menu at a
 * time, on the launcher state's own word.
 */
#include "../Check.h"

extern "C"
{
#include "item_menu_rule.h"
#include "launcher_state.h"
}

#include <cstdint>

namespace
{
/** An attempt that counts its runs, sees the claim as it runs and answers as told. */
struct Attempt
{
    launcher_state *state;
    int answer;
    int runs;
    std::uint32_t claim_seen;
    /** What a second claimant got while this attempt held the claim; -1 when none asked. */
    int nested;
};

int Run(void *request)
{
    Attempt *attempt = static_cast<Attempt *>(request);
    ++attempt->runs;
    attempt->claim_seen = attempt->state->menu_opening;
    return attempt->answer;
}

/** Runs as the first claimant and, while it holds the claim, lets a second one ask. */
int RunWithSecondClaimant(void *request)
{
    Attempt *attempt = static_cast<Attempt *>(request);
    Attempt second = {attempt->state, 1, 0, 0, -1};
    attempt->nested = item_menu_rule_open_once(&attempt->state->menu_opening, Run, &second);
    CHECK_EQUAL(0, second.runs);
    return Run(request);
}

launcher_state NewState()
{
    launcher_state state;
    launcher_state_init(&state);
    return state;
}
} // namespace

TEST(TheMenuIsOpenedUnderTheClaimWhichIsGivenBackAfter)
{
    launcher_state state = NewState();
    Attempt attempt = {&state, 1, 0, 0, -1};
    CHECK_EQUAL(1, item_menu_rule_open_once(&state.menu_opening, Run, &attempt));
    CHECK_EQUAL(1, attempt.runs);
    CHECK_EQUAL(1u, attempt.claim_seen);
    CHECK_EQUAL(0u, state.menu_opening);
}

TEST(ASecondClaimantLosesWhileTheFirstHoldsTheClaim)
{
    launcher_state state = NewState();
    Attempt first = {&state, 1, 0, 0, -1};
    CHECK_EQUAL(1, item_menu_rule_open_once(&state.menu_opening, RunWithSecondClaimant, &first));
    CHECK_EQUAL(0, first.nested);
    CHECK_EQUAL(1, first.runs);
    CHECK_EQUAL(0u, state.menu_opening);
}

TEST(TheClaimGivenBackLetsTheNextClaimantIn)
{
    launcher_state state = NewState();
    Attempt first = {&state, 1, 0, 0, -1};
    Attempt next = {&state, 1, 0, 0, -1};
    CHECK_EQUAL(1, item_menu_rule_open_once(&state.menu_opening, Run, &first));
    CHECK_EQUAL(1, item_menu_rule_open_once(&state.menu_opening, Run, &next));
    CHECK_EQUAL(1, next.runs);
    CHECK_EQUAL(0u, state.menu_opening);
}

TEST(AFailedOpenGivesTheClaimBackToo)
{
    launcher_state state = NewState();
    Attempt failing = {&state, 0, 0, 0, -1};
    CHECK_EQUAL(0, item_menu_rule_open_once(&state.menu_opening, Run, &failing));
    CHECK_EQUAL(1, failing.runs);
    CHECK_EQUAL(0u, state.menu_opening);
    Attempt next = {&state, 1, 0, 0, -1};
    CHECK_EQUAL(1, item_menu_rule_open_once(&state.menu_opening, Run, &next));
}

TEST(AClaimHeldElsewhereIsLeftToItsHolder)
{
    launcher_state state = NewState();
    state.menu_opening = 1;
    Attempt attempt = {&state, 1, 0, 0, -1};
    CHECK_EQUAL(0, item_menu_rule_open_once(&state.menu_opening, Run, &attempt));
    CHECK_EQUAL(0, attempt.runs);
    CHECK_EQUAL(1u, state.menu_opening);
}
