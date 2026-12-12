// Veltrix-Ultimate 2.0 - strategic planning module (implementation)
// Copyright (C) 2026 Veltrix Project
// SPDX-License-Identifier: GPL-3.0-or-later
#include "planner.h"
#include "bitboard.h"
#include "evaluate.h"
#include "movegen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Veltrix {
namespace Plan {

namespace {

int value_of_pt(PieceType pt) {
    static const int v[7] = { 100, 320, 330, 500, 950, 10000, 0 };
    return v[pt];
}

U64 king_zone_of(int ksq) { return KingAttacks[ksq] | BB::square_bb(ksq); }

// true if the side to move has a pawn that is passed (no enemy pawns in front
// on same/adjacent files) and reasonably advanced
U64 advanced_passers(const Position& pos, Color c) {
    U64 out = 0;
    U64 pawns = pos.pieces(c, PAWN);
    U64 enemy = pos.pieces(~c, PAWN);
    while (pawns) {
        int sq = BB::pop_lsb_sq(pawns);
        const int f = file_of(sq);
        U64 front = forward_ranks_bb(c, rank_of(sq)) & (file_bb(f) | adjacent_files_bb(f));
        if (front & enemy) continue;
        const int rr = relative_rank(c, sq);
        if (rr >= 3) out |= BB::square_bb(sq);
    }
    return out;
}

} // anonymous namespace

// -------------------------------------------------------------- complexity --
ComplexityReport analyze(Position& pos) {
    ComplexityReport r;
    const Color us = pos.side_to_move();
    const Color them = ~us;
    const U64 occ = pos.pieces();

    ExtMove moves[MAX_MOVES];
    const int nLegal = generate_legal(pos, moves);
    r.legalMoves = nLegal;

    // how much tactical activity exists?
    int caps = 0, checks = 0, hangingUs = 0, hangingThem = 0;
    for (int i = 0; i < nLegal; ++i) {
        const Move m = moves[i].move;
        if (pos.is_capture(m)) ++caps;
        // would this move give check? cheap: apply, test, undo (root-only)
        pos.do_move(m);
        if (pos.in_check()) ++checks;
        pos.undo_move(m);
    }
    r.capsAvailable = caps;
    r.checksAvailable = checks;

    // hanging pieces: for every enemy piece, is there a capture with SEE >= 0?
    {
        U64 theirs = pos.pieces(them) & ~pos.pieces(them, KING);
        while (theirs) {
            const int sq = BB::pop_lsb_sq(theirs);
            // attackers of sq from our side
            U64 att = pos.attackers_to(sq, occ) & pos.pieces(us);
            if (!att) continue;
            // construct the capture move and SEE it
            const Move m = make_move(BB::lsb(att), sq);
            if (pos.see_ge(m, 0)) ++hangingThem;
        }
        U64 ours = pos.pieces(us) & ~pos.pieces(us, KING);
        while (ours) {
            const int sq = BB::pop_lsb_sq(ours);
            U64 att = pos.attackers_to(sq, occ) & pos.pieces(them);
            if (!att) continue;
            // approximate "is our piece actually hanging": simulate the
            // capture by each attacker and SEE it
            U64 a2 = att;
            bool profitable = false;
            while (a2) {
                const int asq = BB::pop_lsb_sq(a2);
                const Move m = make_move(asq, sq);
                if (pos.see_ge(m, 0)) { profitable = true; break; }
            }
            if (profitable) ++hangingUs;
        }
    }
    r.hangingOurs = hangingUs;
    r.hangingTheirs = hangingThem;

    // material imbalance (centipawns, stm view)
    int bal = 0;
    for (int pt = PAWN; pt <= QUEEN; ++pt)
        bal += (pos.count(us, PieceType(pt)) - pos.count(them, PieceType(pt))) * value_of_pt(PieceType(pt));
    r.materialImbalance = bal;

    // ----- scoring -----
    int c = 22;
    if (nLegal <= 8) c += 12;              // forced-ish positions: precision
    else if (nLegal <= 18) c += 6;
    else if (nLegal >= 40) c += 4;         // very wide positions
    c += std::min(4, caps) * 4;            // capture-rich
    c += std::min(4, checks) * 5;          // check-rich
    c += std::min(3, hangingUs) * 10;      // our stuff hangs -> think hard
    c += std::min(3, hangingThem) * 6;     // their stuff hangs -> opportunity
    const int absBal = std::abs(bal);
    if (absBal >= 150) c += 8;
    if (absBal >= 450) c += 8;             // imbalanced: wrong decision = lost
    // material phase: 24 = full middlegame, low = endgame
    const int phaseMat = std::min(24,
        (pos.count(WHITE, QUEEN) + pos.count(BLACK, QUEEN)) * 10 +
        (pos.count(WHITE, ROOK) + pos.count(BLACK, ROOK)) * 5 +
        (pos.count(WHITE, BISHOP) + pos.count(BLACK, BISHOP)) * 3 +
        (pos.count(WHITE, KNIGHT) + pos.count(BLACK, KNIGHT)) * 3);
    if (phaseMat >= 12) {
        const int kUs = pos.king_sq(us);
        const int kThem = pos.king_sq(them);
        if (relative_rank(us, kUs) >= 2) c += 6;                       // king advanced
        if ((king_zone_of(kThem) & pos.pieces(us, PAWN)) || (BB::popcnt(pos.attackers_to(kThem) & pos.pieces(us)) >= 2)) c += 10;
        if (advanced_passers(pos, us) || advanced_passers(pos, them)) c += 6;
        bool promoUs = false, promoThem = false;
        { U64 b = pos.pieces(us, PAWN);   while (b) { int s = BB::pop_lsb_sq(b); if (relative_rank(us, s) >= 6)   promoUs = true; }
          b = pos.pieces(them, PAWN);     while (b) { int s = BB::pop_lsb_sq(b); if (relative_rank(them, s) >= 6) promoThem = true; } }
        if (promoUs || promoThem) c += 6;
    }
    if (phaseMat <= 8) c += 6;             // endgame: precision matters
    r.complexity = std::max(0, std::min(100, c));

    // criticality: danger right now
    int crit = 0;
    crit += std::min(3, hangingUs) * 28;
    if (pos.in_check()) crit += 25;
    if (checks >= 2) crit += 12;
    if (hangingUs >= 1 && hangingThem == 0) crit += 15;
    crit += std::min(2, caps) * 5;
    r.criticality = std::max(0, std::min(100, crit));

    char buf[160];
    std::snprintf(buf, sizeof(buf),
                  "moves=%d caps=%d checks=%d hanging(ours/theirs)=%d/%d bal=%+d",
                  nLegal, caps, checks, hangingUs, hangingThem, bal);
    r.summary = buf;
    return r;
}

// ---------------------------------------------------------------- plans ----
namespace {

// approximate piece activity (mobility + placement heuristics)
int piece_activity(const Position& pos, Color us, Piece p, int sq) {
    const Color them = ~us;
    const PieceType pt = ptype_of(p);
    const U64 occ = pos.pieces();
    int act = 0;
    switch (pt) {
    case KNIGHT: {
        act += 4 * BB::popcnt(KnightAttacks[sq] & ~pos.pieces(us));
        const int cd = std::abs(2 * file_of(sq) - 7) + std::abs(2 * rank_of(sq) - 7);
        act -= cd / 2;
        break;
    }
    case BISHOP: {
        act += 3 * BB::popcnt(bishop_attacks(occ, sq) & ~pos.pieces(us));
        break;
    }
    case ROOK: {
        const int f = file_of(sq);
        U64 fp = file_bb(f) & pos.pieces(PAWN);
        if (!fp) act += 8;
        else if (!(file_bb(f) & pos.pieces(us, PAWN))) act += 4;
        if (relative_rank(us, sq) >= 6) act += 6;
        break;
    }
    case QUEEN: {
        act += 2 * BB::popcnt(attacks_bb(QUEEN, sq, occ) & ~pos.pieces(us));
        break;
    }
    default: break;
    }
    (void)them;
    return act;
}

int worst_piece_sq(const Position& pos, Color us) {
    int worstSq = SQ_NONE;
    int worstAct = 1 << 20;
    for (int sq = 0; sq < 64; ++sq) {
        const Piece p = pos.piece_on(sq);
        if (p == NO_PIECE || color_of(p) != us) continue;
        const PieceType pt = ptype_of(p);
        if (pt == PAWN || pt == KING) continue;
        // undeveloped back-rank minors are the classic "worst piece"
        const int relRank = relative_rank(us, sq);
        int act = piece_activity(pos, us, p, sq);
        if (relRank == 0 && (pt == KNIGHT || pt == BISHOP)) act -= 8;
        if (act < worstAct) { worstAct = act; worstSq = sq; }
    }
    return worstSq;
}

} // anonymous namespace

PlanState formulate(Position& pos) {
    PlanState p;
    p.side = pos.side_to_move();
    const Color us = p.side;
    const Color them = ~us;

    // material phase: 24 = full middlegame, low = endgame
    const int phaseMat = std::min(24,
        (pos.count(WHITE, QUEEN) + pos.count(BLACK, QUEEN)) * 10 +
        (pos.count(WHITE, ROOK) + pos.count(BLACK, ROOK)) * 5 +
        (pos.count(WHITE, BISHOP) + pos.count(BLACK, BISHOP)) * 3 +
        (pos.count(WHITE, KNIGHT) + pos.count(BLACK, KNIGHT)) * 3);

    const ComplexityReport cr = analyze(pos);

    // enemy king exposure -> attack
    {
        const int ksq = pos.king_sq(them);
        const U64 zone = king_zone_of(ksq);
        const int attackers = BB::popcnt(pos.attackers_to(ksq) & pos.pieces(us));
        const int zoneTouch = BB::popcnt(pos.pieces(us, KNIGHT, BISHOP, ROOK, QUEEN) &
                                         (zone | (zone << 8) | (zone >> 8)));
        int atkScore = attackers * 18 + zoneTouch * 6;
        // open lines toward the enemy king
        const int kf = file_of(ksq);
        for (int df = -1; df <= 1; ++df) {
            const int f = kf + df;
            if (f < 0 || f > 7) continue;
            if (!(file_bb(f) & pos.pieces(PAWN))) atkScore += 8;
            else if (!(file_bb(f) & pos.pieces(us, PAWN))) atkScore += 3;
        }
        if (phaseMat >= 10 && atkScore >= 40) {
            p.id = PLAN_KING_ATTACK;
            p.confidence = std::min(95, 40 + atkScore / 3);
            p.targetSquares = zone;
            p.shortTerm = "bring pieces into the enemy king zone, open lines";
            p.longTerm = "kingside mating attack";
            return p;
        }
    }

    // passers -> push
    {
        const U64 passers = advanced_passers(pos, us);
        if (passers) {
            const int cnt = BB::popcnt(passers);
            int bestSq = BB::lsb(passers);
            int bestRR = 0;
            U64 b = passers;
            while (b) {
                const int sq = BB::pop_lsb_sq(b);
                const int rr = relative_rank(us, sq);
                if (rr > bestRR) { bestRR = rr; bestSq = sq; }
            }
            if (phaseMat <= 14 || bestRR >= 4 || cnt >= 2 || std::abs(cr.materialImbalance) >= 150) {
                p.id = PLAN_PASSED_PUSH;
                p.confidence = std::min(92, 45 + bestRR * 7 + cnt * 5);
                p.targetSquares = BB::square_bb(bestSq);
                p.shortTerm = std::string("advance and escort the passer on ") +
                              sq_to_str(bestSq);
                p.longTerm = bestRR >= 5 ? "promote the passer" : "create a decisive passed pawn";
                return p;
            }
        }
    }

    // open files -> heavy pieces
    {
        U64 ourRooks = pos.pieces(us, ROOK) | pos.pieces(us, QUEEN);
        int bestFile = -1, bestScore = 0;
        for (int f = 0; f < 8; ++f) {
            const U64 fb = file_bb(f);
            const bool ownP = fb & pos.pieces(us, PAWN);
            const bool oppP = fb & pos.pieces(them, PAWN);
            if (ownP) continue;
            int sc = (!oppP) ? 10 : 5;
            // does the file point at the enemy king?
            if (std::abs(f - file_of(pos.king_sq(them))) <= 1) sc += 8;
            if (fb & ourRooks) sc += 3;   // already there, keep improving
            if (sc > bestScore) { bestScore = sc; bestFile = f; }
        }
        if (bestScore >= 12 && phaseMat >= 8) {
            p.id = PLAN_ROOK_FILE;
            p.confidence = std::min(85, 40 + bestScore * 2);
            p.targetSquares = file_bb(bestFile);
            p.shortTerm = std::string("seize the ") + char('a' + bestFile) + "-file";
            p.longTerm = "dominate the open file and invade the 7th/8th rank";
            return p;
        }
    }

    // in danger -> defend
    if (cr.hangingOurs >= 2 || (cr.criticality >= 55)) {
        p.id = PLAN_DEFENSE;
        p.confidence = std::min(90, 45 + cr.criticality / 2);
        p.targetSquares = king_zone_of(pos.king_sq(us));
        p.shortTerm = "consolidate: defuse threats, regroup, keep material";
        p.longTerm = "reach a safe, sound position before counter-attacking";
        return p;
    }

    // worst piece -> improve
    {
        const int wsq = worst_piece_sq(pos, us);
        if (wsq != SQ_NONE && phaseMat >= 6) {
            p.id = PLAN_PIECE_IMPROVE;
            p.confidence = 55 + std::min(25, (phaseMat * 2));
            p.targetSquares = BB::square_bb(wsq);
            p.shortTerm = std::string("activate the ") +
                          (ptype_of(pos.piece_on(wsq)) == KNIGHT ? "knight" :
                           ptype_of(pos.piece_on(wsq)) == BISHOP ? "bishop" :
                           ptype_of(pos.piece_on(wsq)) == ROOK   ? "rook"   : "queen")
                          + " on " + sq_to_str(wsq);
            p.longTerm = "full coordination before committing to a plan";
            return p;
        }
    }

    // default: space / development
    p.id = PLAN_SPACE;
    p.confidence = 45;
    p.targetSquares = (BB::RANK_4 | BB::RANK_5) & ~pos.pieces();
    p.shortTerm = "gain space and complete development";
    p.longTerm = "choose a plan once the position develops";
    return p;
}

int move_bonus(const Position& pos, Move m) {
    const PlanState p = active();
    if (p.id == PLAN_NONE) return 0;
    if (p.side != pos.side_to_move()) return 0;
    const int from = from_sq(m), to = to_sq(m);
    if (pos.is_capture(m) || is_promotion(m)) return 0;

    switch (p.id) {
    case PLAN_KING_ATTACK: {
        if (p.targetSquares & BB::square_bb(to)) return 700;
        // moves that open a line toward the enemy king zone
        if (ptype_of(pos.piece_on(from)) == PAWN &&
            (p.targetSquares & BB::square_bb(to + (p.side == WHITE ? 8 : -8))))
            return 500;
        return 0;
    }
    case PLAN_PASSED_PUSH: {
        if (ptype_of(pos.piece_on(from)) == PAWN &&
            (file_bb(file_of(to)) & p.targetSquares))
            return 800;
        // any piece move that guards the passer's path
        const int passerSq = BB::lsb(p.targetSquares);
        if ((pos.pieces(p.side) & BB::square_bb(from)) &&
            (PawnAttacks[~p.side][to] & BB::square_bb(passerSq) ||
             to == passerSq + (p.side == WHITE ? 8 : -8)))
            return 500;
        return 0;
    }
    case PLAN_ROOK_FILE: {
        const PieceType pt = ptype_of(pos.piece_on(from));
        if ((pt == ROOK || pt == QUEEN) && (p.targetSquares & BB::square_bb(to))) return 700;
        // pawns clearing the file
        if (pt == PAWN && !(file_bb(file_of(from)) & pos.pieces(PAWN)) &&
            (p.targetSquares & file_bb(file_of(from))))
            return 400;
        return 0;
    }
    case PLAN_PIECE_IMPROVE: {
        if (from == BB::lsb(p.targetSquares)) return 900;
        return 0;
    }
    case PLAN_DEFENSE: {
        // moves that guard our king zone or recapture material
        if (p.targetSquares & BB::square_bb(to)) return 400;
        return 0;
    }
    case PLAN_SPACE: {
        if (p.targetSquares & BB::square_bb(to)) return 350;
        return 0;
    }
    default: return 0;
    }
}

namespace {
PlanState gActive;
}

void set_active(const PlanState& p) { gActive = p; }
PlanState active() { return gActive; }

const char* plan_name(PlanId id) {
    switch (id) {
    case PLAN_KING_ATTACK:   return "KING-ATTACK";
    case PLAN_PASSED_PUSH:   return "PASSED-PUSH";
    case PLAN_ROOK_FILE:     return "ROOK-FILE";
    case PLAN_PIECE_IMPROVE: return "PIECE-IMPROVE";
    case PLAN_SPACE:         return "SPACE";
    case PLAN_DEFENSE:       return "DEFENSE";
    default:                 return "NONE";
    }
}

} // namespace Plan
} // namespace Veltrix
