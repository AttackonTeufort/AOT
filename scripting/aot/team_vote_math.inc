// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_TEAM_VOTE_MATH_INCLUDED
    #endinput
#endif
#define _AOT_TEAM_VOTE_MATH_INCLUDED

// AOT: the count of a side vote (team_vote.inc) and the wait before a player
// may start another (github.com/AttackonTeufort/AOT/issues/85). Arithmetic
// only, no game state: the plugin and its unit test
// (tests/aot_team_vote_test.sp) both include it.
//
// A vote counts its yes votes against the humans on a team when it ends,
// not against the votes cast nor a count from its start, so one player cannot
// pass it alone while the others look away. With three humans or more it
// needs two yes votes at least.

#define AOT_SIDE_VOTE_LEAST_SHARE 0.01
// With this many humans or more, one yes vote is never enough.
#define AOT_SIDE_VOTE_GROUP 3

// Yes votes a side vote needs, of this many humans, at this share (0.01-1).
stock int GetAotSideVotesNeeded(int humans, float share)
{
    if (humans < 1)
    {
        humans = 1;
    }
    if (share < AOT_SIDE_VOTE_LEAST_SHARE)
    {
        share = AOT_SIDE_VOTE_LEAST_SHARE;
    }
    else if (share > 1.0)
    {
        share = 1.0;
    }
    // A float share is a little off: 0.6 of 5 must stay 3, not 4.
    int needed = RoundToCeil(float(humans) * share - 0.001);
    if (needed < 1)
    {
        needed = 1;
    }
    if (humans >= AOT_SIDE_VOTE_GROUP && needed < 2)
    {
        needed = 2;
    }
    return needed > humans ? humans : needed;
}

stock bool HasAotSideVotePassed(int yes, int humans, float share)
{
    return yes >= GetAotSideVotesNeeded(humans, share);
}

// Seconds before a player may start another side vote. now and startedAt are
// in real seconds (GetEngineTime); startedAt 0: it never started one. A vote
// that failed makes it wait failedWait (never less than wait), else wait.
stock float GetAotSideVoteWait(float now, float startedAt, bool failed, float wait, float failedWait)
{
    if (startedAt <= 0.0)
    {
        return 0.0;
    }
    float gap = failed && failedWait > wait ? failedWait : wait;
    float left = startedAt + gap - now;
    return left > 0.0 ? left : 0.0;
}
