// Veltrix-Ultimate 2.0 - hand-crafted position evaluation (tapered)
// Copyright (C) 2026 Veltrix Project
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "position.h"
#include <string>

namespace Veltrix {

namespace Eval {

// ------------------------------------------------------- tunable scales ----
// Scale factors (percent, 100 = neutral) applied to each term group of the
// hand-crafted evaluation. They exist so the evaluation can be *trained
// against Stockfish*: the tuning scripts in ../training set these via UCI
// options and measure the loss against Stockfish's scores for the same
// positions; the best set is saved to a weights file and shipped with the
// engine (weights/veltrix_ultimate.eval).
struct EvalScales {
    int pst        = 100;   // piece-square tables (material untouched)
    int mobility   = 100;
    int kingSafety = 100;   // king-ring attack units
    int shelter    = 100;   // pawn shield in front of the king
    int pawnStruct = 100;   // isolated / doubled / backward
    int passed     = 100;   // passed pawns (+ protected passers)
    int bishopPair = 100;
    int outpost    = 100;
    int rookFile   = 100;   // open / semi-open files
    int rook7th    = 100;
    int rookPasser = 100;   // rook behind a passed pawn (new term)
    int kingPasser = 100;   // king proximity to passers in endgames (new term)
    int mopUp      = 100;
    int tempoCp    = 15;    // absolute tempo bonus in centipawns
};

extern EvalScales gScales;

// load a weights file ("Key=value" lines). Returns true on success.
bool load_weights_file(const std::string& path);
// apply a single scale by UCI-style name ("ScaleMobility" etc.), returns true
// if the name was recognised
bool set_scale_by_name(const std::string& name, int value);
// list of tunable option names, for the UCI options table
const char* const* scale_option_names();
int scale_option_count();

// static evaluation from the perspective of the side to move
Value evaluate(const Position& pos);

// detailed textual breakdown (for the UCI "eval" command)
std::string trace(const Position& pos);

} // namespace Eval
} // namespace Veltrix
