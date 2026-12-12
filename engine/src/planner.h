// Veltrix-Ultimate 2.0 - strategic planning module
// Copyright (C) 2026 Veltrix Project
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The planner is what turns Veltrix-Ultimate from a "one-move-at-a-time"
// searcher into a bot that plays with a multi-step agenda. Before every
// search it formulates a plan (short-term task + long-term goal) from static
// and dynamic features of the position, prints it over UCI (`info string`),
// and feeds small ordering bonuses into the root candidate ordering so the
// moves that advance the plan are examined first. The plan NEVER distorts the
// evaluation or the search scores themselves - it is a decision/agenda layer,
// so it can steer speed without ever making a move objectively worse.
#pragma once

#include "position.h"
#include <string>

namespace Veltrix {
namespace Plan {

// ------------------------------------------------------------- complexity --
// A 0..100 measure of how "critical" the current position is. Used by the
// Autonomous Time Controller to decide how long to think, and printed for
// observability. Fast (root-only, once per move).
struct ComplexityReport {
    int complexity = 0;    // 0..100: how much care/thought this position needs
    int criticality = 0;   // 0..100: how much danger/opportunity exists right now
    int legalMoves = 0;
    int hangingOurs = 0;   // our pieces that can be profitably captured
    int hangingTheirs = 0;
    int checksAvailable = 0;
    int capsAvailable = 0;
    int materialImbalance = 0;  // centipawns, from side-to-move's view
    std::string summary;
};

ComplexityReport analyze(Position& pos);

// ------------------------------------------------------------------ plans --
enum PlanId : int {
    PLAN_NONE = 0,
    PLAN_KING_ATTACK,    // hunt the enemy king (open lines, piece traffic)
    PLAN_PASSED_PUSH,    // escort a passer down the board
    PLAN_ROOK_FILE,      // seize open / semi-open files with the heavy pieces
    PLAN_PIECE_IMPROVE,  // activate the worst-placed piece
    PLAN_SPACE,          // gain space with pawn advances in the centre/flanks
    PLAN_DEFENSE,        // consolidate: king shelter, defuse enemy attack
    PLAN_NB
};

struct PlanState {
    PlanId id = PLAN_NONE;
    Color side = WHITE;              // side the plan belongs to
    U64 targetSquares = 0;           // squares the plan cares about
    int confidence = 50;             // 0..100
    std::string shortTerm;           // e.g. "double rooks on the f-file"
    std::string longTerm;            // e.g. "kingside mating attack"
};

// formulate a plan for the side to move (called at root and on PV changes)
PlanState formulate(Position& pos);

// ordering bonus (0..~1200) for a root move that advances the current plan
int move_bonus(const Position& pos, Move m);

// access the plan active for the ongoing search (set by the main thread)
void set_active(const PlanState& p);
PlanState active();

const char* plan_name(PlanId id);

} // namespace Plan
} // namespace Veltrix
