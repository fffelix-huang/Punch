#include "evaluate.h"

#include <algorithm>
#include <array>

#include "chess/attacks.h"
#include "chess/bitboard.h"
#include "chess/board.h"
#include "chess/types.h"

namespace punch::eval {

namespace {

struct Score {
  int mg;
  int eg;

  constexpr Score() : mg(0), eg(0) {}
  constexpr Score(int m, int e) : mg(m), eg(e) {}

  constexpr Score operator+(const Score& o) const {
    return {mg + o.mg, eg + o.eg};
  }
  constexpr Score operator-(const Score& o) const {
    return {mg - o.mg, eg - o.eg};
  }
  constexpr Score& operator+=(const Score& o) {
    mg += o.mg;
    eg += o.eg;
    return *this;
  }
  constexpr Score& operator-=(const Score& o) {
    mg -= o.mg;
    eg -= o.eg;
    return *this;
  }
};

// Phase weight: N=1, B=1, R=2, Q=4. Pawns and Kings are 0.
constexpr int kPhaseWeights[PieceType::kPieceTypeNb] = {0, 0, 1, 1, 2, 4, 0};
constexpr int kMaxPhase = 24;

// Piece-Square Tables (oriented A8-H1)
constexpr std::array<std::array<Score, Square::kSquareNb>,
                     PieceType::kPieceTypeNb>
    kPieceSquareTables = {
        {// Empty index 0 (PieceType::kNoPieceType)
         {},

         // Pawn (PieceType::kPawn = 1)
         {{{0, 0},    {0, 0},     {0, 0},    {0, 0},     {0, 0},    {0, 0},
           {0, 0},    {0, 0},     {98, 178}, {134, 173}, {61, 158}, {95, 134},
           {68, 147}, {126, 132}, {34, 165}, {-11, 187}, {-6, 94},  {7, 100},
           {26, 85},  {31, 67},   {65, 56},  {56, 53},   {25, 82},  {-20, 84},
           {-14, 32}, {13, 24},   {6, 13},   {21, 5},    {23, -2},  {12, 4},
           {17, 17},  {-23, 17},  {-27, 13}, {-2, 9},    {-5, -3},  {12, -7},
           {17, -7},  {6, -8},    {10, 3},   {-25, -1},  {-26, 4},  {-4, 7},
           {-4, -6},  {-10, 1},   {3, 0},    {3, -5},    {33, -1},  {-12, -8},
           {-35, 13}, {-1, 8},    {-20, 8},  {-23, 10},  {-15, 13}, {24, 0},
           {38, 2},   {-22, -7},  {0, 0},    {0, 0},     {0, 0},    {0, 0},
           {0, 0},    {0, 0},     {0, 0},    {0, 0}}},

         // Knight (PieceType::kKnight = 2)
         {{{-167, -58}, {-89, -38}, {-34, -13},  {-49, -28}, {61, -31},
           {-97, -27},  {-15, -63}, {-107, -99}, {-73, -25}, {-41, 8},
           {72, 25},    {36, 2},    {23, 7},     {62, 42},   {7, -15},
           {-17, -10},  {-47, -24}, {60, -20},   {37, 10},   {65, 9},
           {84, -1},    {129, -9},  {73, -19},   {44, -41},  {-9, -17},
           {17, 3},     {19, 22},   {53, 22},    {37, 22},   {69, 11},
           {18, 8},     {22, -18},  {-13, -18},  {4, -6},    {16, 16},
           {13, 25},    {28, 16},   {19, 17},    {21, 4},    {-8, -18},
           {-23, -23},  {-9, -3},   {12, -1},    {10, 15},   {19, 10},
           {17, -3},    {25, -20},  {-16, -22},  {-29, -42}, {-53, -20},
           {-12, -10},  {38, -5},   {-13, 2},    {-28, -20}, {-31, -23},
           {-27, -44},  {-63, -29}, {-9, -51},   {-23, -23}, {-15, -15},
           {-22, -22},  {-18, -18}, {-50, -50},  {-64, -64}}},

         // Bishop (PieceType::kBishop = 3)
         {{{-29, -14}, {4, -21},   {-82, -11}, {-37, -8},  {-25, -7},
           {-42, -9},  {7, -17},   {-8, -24},  {-26, -8},  {16, -4},
           {-18, 7},   {-13, -12}, {30, -3},   {59, -13},  {18, -4},
           {-47, -14}, {-16, 2},   {37, -8},   {43, 0},    {40, -1},
           {35, -2},   {50, 6},    {37, 0},    {-2, 4},    {-4, -3},
           {5, 9},     {19, 12},   {50, 9},    {37, 14},   {37, 10},
           {7, 3},     {-2, 2},    {-6, -6},   {13, 3},    {13, 13},
           {26, 19},   {34, 7},    {12, 10},   {10, -3},   {4, -9},
           {0, -12},   {15, -3},   {15, 8},    {15, 10},   {14, 13},
           {27, 3},    {18, -7},   {10, -15},  {4, -14},   {15, -18},
           {16, -7},   {0, -1},    {7, 4},     {21, -9},   {33, -15},
           {1, -27},   {-33, -23}, {-3, -9},   {-14, -23}, {-21, -5},
           {-13, -9},  {-12, -16}, {-39, -5},  {-21, -17}}},

         // Rook (PieceType::kRook = 4)
         {{{32, 13},  {42, 10},  {32, 18},  {51, 15},   {63, 12},  {9, 12},
           {31, 8},   {43, 5},   {27, 11},  {32, 13},   {58, 13},  {62, 11},
           {80, -3},  {67, 3},   {26, 8},   {44, 3},    {-5, 7},   {19, 7},
           {26, 7},   {36, 5},   {17, 4},   {45, -3},   {61, -5},  {16, -3},
           {-24, 4},  {-11, 3},  {7, 13},   {26, 1},    {24, 2},   {35, 1},
           {-8, -1},  {-20, 2},  {-36, 3},  {-26, 5},   {-12, 8},  {-1, 4},
           {9, -5},   {-7, -6},  {6, -8},   {-23, -11}, {-45, -4}, {-25, 0},
           {-16, -5}, {-17, -1}, {3, -7},   {0, -12},   {-5, -8},  {-33, -16},
           {-44, -6}, {-16, -6}, {-20, 0},  {-9, 2},    {-1, -9},  {11, -9},
           {-6, -11}, {-71, -3}, {-19, -9}, {-13, 2},   {1, 3},    {17, -1},
           {16, -5},  {7, -13},  {-37, 4},  {-26, -20}}},

         // Queen (PieceType::kQueen = 5)
         {{{-28, -9},  {0, 22},    {29, 22},   {12, 27},   {59, 27},
           {44, 19},   {43, 10},   {45, 20},   {-24, -17}, {-39, 20},
           {-5, 32},   {1, 41},    {-16, 58},  {57, 25},   {28, 30},
           {54, 0},    {-13, -20}, {-17, 6},   {7, 9},     {8, 49},
           {29, 47},   {56, 35},   {47, 19},   {57, 9},    {-27, 3},
           {-27, 22},  {-16, 24},  {-16, 45},  {-1, 57},   {17, 40},
           {-2, 57},   {1, 36},    {-9, -18},  {-26, 28},  {-9, 19},
           {-10, 47},  {-2, 31},   {-4, 34},   {3, 12},    {-3, 11},
           {-14, -16}, {2, -27},   {-11, 15},  {-2, 6},    {-5, 9},
           {2, 17},    {14, 10},   {5, 5},     {-35, -22}, {-8, -23},
           {11, -30},  {2, -16},   {8, -16},   {15, -23},  {-3, -36},
           {1, -32},   {-1, -33},  {-18, -28}, {-9, -22},  {10, -43},
           {-15, -5},  {-25, -32}, {-31, -20}, {-50, -41}}},

         // King (PieceType::kKing = 6)
         {{{-65, -74}, {23, -35}, {16, -18}, {-15, -18}, {-56, -11}, {-34, 15},
           {2, 4},     {13, -17}, {29, -12}, {-1, 17},   {-20, 14},  {-7, 17},
           {-8, 17},   {-4, 38},  {-38, 23}, {-29, 11},  {-9, 10},   {24, 22},
           {2, 23},    {-16, 15}, {-20, 32}, {6, 16},    {22, 25},   {-22, 9},
           {-17, -8},  {-20, 22}, {-12, 24}, {-27, 27},  {-30, 26},  {-25, 33},
           {-14, 26},  {-36, 3},  {-49, 18}, {-1, -4},   {-27, 21},  {-39, 24},
           {-46, 27},  {-44, 23}, {-33, 9},  {-51, 11},  {-14, 19},  {-14, 12},
           {-22, 11},  {-46, 5},  {-44, 7},  {-30, 3},   {-15, 5},   {-27, 0},
           {1, 14},    {7, 11},   {-8, 9},   {-64, 24},  {-43, 14},  {-16, 17},
           {9, 17},    {8, 10},   {-15, 10}, {36, 54},   {12, 23},   {-54, -26},
           {8, 45},    {-28, 31}, {24, 27},  {14, 20}}}}};

constexpr std::array<std::array<Bitboard, Square::kSquareNb>, Color::kColorNb>
    kPassedPawnMask = [] {
      std::array<std::array<Bitboard, Square::kSquareNb>, Color::kColorNb>
          masks{};

      auto passed_pawn_mask = [](Square sq, Color c) -> Bitboard {
        File f = FileOf(sq);
        Rank r = RankOf(sq);

        Bitboard front = 0ULL;
        if (c == Color::kWhite) {
          if (r < Rank::kRank8) {
            front = (~0ULL) << (Direction::kNorth * (r + 1));
          }
        } else {
          if (r > Rank::kRank1) {
            front = (~0ULL) >> (Direction::kNorth * (8 - r));
          }
        }

        Bitboard adjacent = GetFileBitboard(f);
        if (f != File::kFileA) {
          adjacent |= GetFileBitboard(static_cast<File>(f - 1));
        }
        if (f != File::kFileH) {
          adjacent |= GetFileBitboard(static_cast<File>(f + 1));
        }

        return front & adjacent;
      };

      for (Color c : {Color::kWhite, Color::kBlack}) {
        for (int s = 0; s < Square::kSquareNb; ++s) {
          Square sq = static_cast<Square>(s);
          masks[c][s] = passed_pawn_mask(sq, c);
        }
      }

      return masks;
    }();

constexpr Value kPassedPawnBonus[] = {Value(0),   Value(0),  Value(30),
                                      Value(30),  Value(45), Value(90),
                                      Value(200), Value(0)};
}  // namespace

Value Evaluate(const ChessBoard& board) {
  Color us = board.SideToMove();
  Value score = 0;
  int coeff = +1;

  // Material Evaluation
  for (Color c : {us, ~us}) {
    for (PieceType pt :
         {PieceType::kPawn, PieceType::kKnight, PieceType::kBishop,
          PieceType::kRook, PieceType::kQueen}) {
      int piece_count = PopCount(board.Pieces(pt, c));
      score += coeff * piece_count * kPieceValue[pt];
    }
    coeff *= -1;
  }

  // Piece Square Table with Tapered Evaluation
  Score pesto_score;
  int phase = 0;

  for (Color c : {Color::kWhite, Color::kBlack}) {
    for (PieceType pt :
         {PieceType::kPawn, PieceType::kKnight, PieceType::kBishop,
          PieceType::kRook, PieceType::kQueen, PieceType::kKing}) {
      Bitboard pieces = board.Pieces(pt, c);

      while (pieces) {
        Square sq = PopLsb(pieces);
        // Table is oriented from A8. For White (A1=0), flip rank. For Black, no
        // flip.
        int table_idx = (c == Color::kWhite) ? (sq ^ 56) : sq;
        Score psq = kPieceSquareTables[pt][table_idx];

        if (c == us) {
          pesto_score += psq;
        } else {
          pesto_score -= psq;
        }

        phase += kPhaseWeights[pt];
      }
    }
  }

  phase = std::min(phase, kMaxPhase);
  Value pesto_eval =
      (pesto_score.mg * phase + pesto_score.eg * (kMaxPhase - phase)) /
      kMaxPhase;
  score += pesto_eval;

  // Mobility Bonus
  for (Color c : {us, ~us}) {
    Bitboard opp_pawns = board.Pieces(PieceType::kPawn, ~c);
    Bitboard opp_pawn_attacks = 0;
    while (opp_pawns) {
      opp_pawn_attacks |= attacks::GetPawnAttacks(PopLsb(opp_pawns), ~c);
    }

    Bitboard mobility_area = ~(board.Us(c) | opp_pawn_attacks);
    Bitboard occ = board.Occupied();
    Value mobility_bonus = 0;

    for (PieceType pt : {PieceType::kKnight, PieceType::kBishop,
                         PieceType::kRook, PieceType::kQueen}) {
      Bitboard pieces = board.Pieces(pt, c);
      while (pieces) {
        Square sq = PopLsb(pieces);
        Bitboard attacks_bb = 0;
        switch (pt) {
          case PieceType::kKnight:
            attacks_bb = attacks::GetKnightAttacks(sq);
            break;
          case PieceType::kBishop:
            attacks_bb = attacks::GetBishopAttacks(sq, occ);
            break;
          case PieceType::kRook:
            attacks_bb = attacks::GetRookAttacks(sq, occ);
            break;
          case PieceType::kQueen:
            attacks_bb = attacks::GetQueenAttacks(sq, occ);
            break;
          default:
            break;
        }
        int count = PopCount(attacks_bb & mobility_area);
        mobility_bonus += (count * (1000 - kPieceValue[pt])) / 300;
      }
    }

    score += coeff * mobility_bonus;
    coeff *= -1;
  }

  // Passed Pawn Bonus
  for (Color c : {us, ~us}) {
    Bitboard us_pawns = board.Pieces(PieceType::kPawn, c);
    Bitboard opp_pawns = board.Pieces(PieceType::kPawn, ~c);

    while (us_pawns) {
      Square sq = PopLsb(us_pawns);
      Bitboard mask = kPassedPawnMask[c][sq];
      if ((opp_pawns & mask) == 0) {
        Rank r = RankOf(sq);
        int relative_rank = (c == Color::kWhite ? r : 7 - r);
        score += coeff * kPassedPawnBonus[relative_rank];
      }
    }

    coeff *= -1;
  }

  // King Zone Attack Bonus
  for (Color c : {us, ~us}) {
    Square opp_king_sq = board.KingSquare(~c);
    Bitboard king_zone_bb =
        attacks::GetKingAttacks(opp_king_sq) | SquareToBitboard(opp_king_sq);

    int attack_count = 0;
    while (king_zone_bb) {
      Square sq = PopLsb(king_zone_bb);
      attack_count += board.IsAttacked(sq, c);
    }

    score += coeff * attack_count * attack_count * 10;
    coeff *= -1;
  }

  // Rook on Open File Bonus
  Bitboard all_pawns = board.Pieces(PieceType::kPawn);

  for (Color c : {us, ~us}) {
    Bitboard rooks = board.Pieces(PieceType::kRook, c);
    int open_file_rooks = 0;

    while (rooks) {
      Square rook = PopLsb(rooks);
      File f = FileOf(rook);
      if ((all_pawns & GetFileBitboard(f)) == 0) {
        open_file_rooks++;
      }
    }

    score += coeff * open_file_rooks * open_file_rooks * 10;
    coeff *= -1;
  }

  return score;
}

}  // namespace punch::eval
