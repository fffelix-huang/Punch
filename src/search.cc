#include "search.h"

#include <algorithm>
#include <chrono>
#include <iostream>

#include "chess/board.h"
#include "chess/movegen.h"
#include "chess/types.h"
#include "evaluate.h"
#include "move_picker.h"
#include "time_manager.h"
#include "transposition_table.h"

namespace punch {

Worker::Worker(TranspositionTable& tt) : tt_(tt) {}
Worker::~Worker() = default;

void SearchTable::Clear() {
  for (auto& c : move_history) {
    for (auto& f : c) {
      f.fill(0);
    }
  }
}

void SearchTable::Age() {
  for (int c = 0; c < Color::kColorNb; ++c) {
    for (int from = 0; from < Square::kSquareNb; ++from) {
      for (int to = 0; to < Square::kSquareNb; ++to) {
        move_history[c][from][to] /= 2;
      }
    }
  }
}

void SearchTable::UpdateHistory(int16_t& entry, int bonus) { entry += bonus; }

void Worker::Clear() { tables_.Clear(); }

Value Worker::QuiescenceSearch(SearchStack* ss, Value alpha, Value beta) {
  const bool root_node = (ss->ply == 0);
  int ply = ss->ply;
  nodes_++;
  seldepth_ = std::max(seldepth_, ply);
  ss->pv_length = 0;

  tm_->CheckTime(*this);

  if (stopped_) {
    return kValueNone;
  }

  // 1. Draw Detection
  if (!root_node && board_.IsDraw()) {
    return kValueDraw;
  }

  // 2. TT Probe
  Key key = board_.GetHashKey();
  TtEntry* entry = tt_.Probe(key);
  Move tt_move = Move::None();

  if (entry->key == key) {
    tt_move = entry->move;
    Value tt_score = ValueFromTt(entry->score, ply);

    if (entry->bound == Bound::kExact) {
      return tt_score;
    }
    if (entry->bound == Bound::kLowerBound && tt_score >= beta) {
      return tt_score;
    }
    if (entry->bound == Bound::kUpperBound && tt_score <= alpha) {
      return tt_score;
    }
  }

  // 3. Static Evaluation
  Value static_eval = eval::Evaluate(board_);
  if (static_eval >= beta) {
    return beta;
  }
  alpha = std::max(alpha, static_eval);

  MovePicker<movegen::MoveGenType::kCaptures> picker(board_, ss, tt_move,
                                                     tables_);

  if (picker.NumMoves() == 0) {
    return static_eval;
  }

  Move m;
  Move best_move = Move::None();
  Value best_score = static_eval;

  while ((m = picker.NextMove()) != Move::None()) {
    // 4. SEE Pruning
    if (!StaticExchangeEvaluation(board_, m, 0)) {
      continue;
    }

    StateInfo st;
    board_.MakeMove(m, st);

    Value score = -QuiescenceSearch(ss + 1, -beta, -alpha);

    board_.UnmakeMove(m);

    if (stopped_) {
      return kValueNone;
    }

    if (score > best_score) {
      best_move = m;
      best_score = score;

      if (score >= beta) {
        break;
      }
    }
    alpha = std::max(alpha, score);
  }

  Bound bound = (best_score >= beta) ? Bound::kLowerBound : Bound::kUpperBound;
  tt_.Store(key, best_move, 0, best_score, bound, ply);

  return best_score;
}

Value Worker::Negamax(SearchStack* ss, int depth, Value alpha, Value beta) {
  const Color us = board_.SideToMove();
  const bool root_node = (ss->ply == 0);
  int ply = ss->ply;
  nodes_++;
  seldepth_ = std::max(seldepth_, ply);
  ss->pv_length = 0;

  tm_->CheckTime(*this);

  if (stopped_) {
    return kValueNone;
  }

  if (!root_node) {
    // 1. Draw Detection
    if (board_.IsDraw()) {
      return kValueDraw;
    }

    // 2. Mate Distance Pruning
    alpha = std::max(MatedIn(ply), alpha);
    beta = std::min(MateIn(ply + 1), beta);
    if (alpha >= beta) {
      return alpha;
    }
  }

  Value eval = eval::Evaluate(board_);

  // 3. TT Probe
  const Value original_alpha = alpha;
  const Key key = board_.GetHashKey();

  TtEntry* entry = tt_.Probe(key);
  Move tt_move = Move::None();

  if (entry->key == key) {
    tt_move = entry->move;
    Value tt_score = ValueFromTt(entry->score, ply);

    if (!root_node && entry->depth >= depth) {
      if (entry->bound == Bound::kExact) {
        return tt_score;
      }
      if (entry->bound == Bound::kLowerBound && tt_score >= beta) {
        return tt_score;
      }
      if (entry->bound == Bound::kUpperBound && tt_score <= alpha) {
        return tt_score;
      }
    }

    if (tt_score != kValueNone) {
      if (entry->bound == Bound::kExact) {
        eval = tt_score;
      }
      if (entry->bound == Bound::kLowerBound && tt_score > eval) {
        eval = tt_score;
      }
      if (entry->bound == Bound::kUpperBound && tt_score < eval) {
        eval = tt_score;
      }
    }
  }

  // 4. Reverse Futility Pruning
  if (!root_node && depth <= 5 && !board_.InCheck()) {
    Value rfp_margin = depth * 75;

    if (eval - rfp_margin >= beta) {
      return (eval + beta) / 2;
    }
  }

  // 5. Null Move Pruning
  Bitboard non_pawn_materials =
      board_.Us(us) & (~board_.Pieces(PieceType::kPawn, us));
  if (depth >= 3 && non_pawn_materials > 0 && !board_.InCheck()) {
    const int R = 2 + depth / 3;

    StateInfo st;
    board_.MakeNullMove(st);

    Value score = -Negamax(ss + 1, depth - 1 - R, -beta, -beta + 1);

    board_.UnmakeNullMove();

    if (stopped_) {
      return kValueNone;
    }

    if (score >= beta) {
      return score;
    }
  }

  // 6. Check Extension
  bool in_check = board_.InCheck();
  if (in_check) {
    ++depth;
  }

  // 7. Quiescence Search
  if (depth <= 0) {
    return QuiescenceSearch(ss, alpha, beta);
  }

  depth = std::min(depth, kMaxPly - 1);

  MovePicker<movegen::MoveGenType::kAll> picker(board_, ss, tt_move, tables_);

  if (picker.NumMoves() == 0) {
    return board_.InCheck() ? MatedIn(ply) : kValueDraw;
  }

  Move m;
  Move best_move = Move::None();
  Value best_score = -kValueInf;
  int move_count = 0;

  movegen::MoveList searched_captures;

  while ((m = picker.NextMove()) != Move::None()) {
    ++move_count;

    bool is_capture = board_.IsCapture(m);
    bool is_quiet =
        m.TypeOf() != MoveType::kPromotion && !is_capture && !in_check;

    if (!root_node) {
      // 8. Late Move Pruning
      if (depth <= 2 && is_quiet) {
        int lmp_threshold = 3 + 3 * depth * depth;
        if (move_count > lmp_threshold) {
          continue;
        }
      }

      // 9. Futility Pruning
      if (move_count > 1 && non_pawn_materials > 0 && is_quiet) {
        Value futility_margin = 110 + depth * 70;

        if (depth <= std::max(move_count / 4, 1) &&
            eval + futility_margin < alpha) {
          continue;
        }
      }
    }

    // 10. Late Move Reduction
    int reduction = 0;
    if (depth >= 3 && move_count > 1 && is_quiet) {
      reduction += depth / 5 + move_count / 10;
      reduction = std::clamp(reduction, 0, depth - 1);
    }

    StateInfo st;
    board_.MakeMove(m, st);

    Value score;
    if (reduction > 0) {
      score = -Negamax(ss + 1, depth - 1 - reduction, -alpha - 1, -alpha);
      if (score > alpha) {
        score = -Negamax(ss + 1, depth - 1, -beta, -alpha);
      }
    } else {
      score = -Negamax(ss + 1, depth - 1, -beta, -alpha);
    }

    board_.UnmakeMove(m);

    if (stopped_) {
      return kValueNone;
    }

    if (score > best_score) {
      best_move = m;
      best_score = score;

      if (score > alpha) {
        alpha = score;

        ss->pv_line[0] = m;
        int next_pv_length = (ss + 1)->pv_length;

        if (next_pv_length > 0) {
          std::copy((ss + 1)->pv_line.begin(),
                    (ss + 1)->pv_line.begin() + next_pv_length,
                    ss->pv_line.begin() + 1);
        }

        ss->pv_length = next_pv_length + 1;

        if (alpha >= beta) {
          int bonus = std::min(depth * depth, 2500);

          if (m != tt_move && is_quiet) {
            // Update Killer Moves
            if (m != ss->killers[0]) {
              ss->killers[1] = ss->killers[0];
              ss->killers[0] = m;
            }

            // Update Move History Heuristic
            tables_.UpdateHistory(
                tables_.move_history[us][m.FromSquare()][m.ToSquare()], bonus);
          }
          break;
        }
      }
    }
  }

  Bound bound = (best_score >= beta)            ? Bound::kLowerBound
                : (best_score > original_alpha) ? Bound::kExact
                                                : Bound::kUpperBound;
  tt_.Store(key, best_move, depth, best_score, bound, ply);

  return best_score;
}

void Worker::IterativeDeepening(int depth_limit) {
  // Initialize Search Stack
  SearchStack ss[kMaxPly + 1];
  for (int ply = 0; ply < kMaxPly; ++ply) {
    ss[ply].ply = ply;
  }

  // Apply aging to search tables
  tables_.Age();

  Move best_move = Move::None();

  Value alpha = -kValueInf;
  Value beta = kValueInf;
  Value delta = 40;

  for (int depth = 1; depth <= depth_limit; ++depth) {
    int fail_count = 0;
    Value score;

    // Aspiration Window
    while (true) {
      score = Negamax(ss, depth, alpha, beta);

      if (stopped_) {
        break;
      }

      if (score <= alpha) {
        beta = (alpha + beta) / 2;
        alpha = std::max(score - delta, -kValueInf);
        delta += delta / 2;
      } else if (score >= beta) {
        alpha = (alpha + beta) / 2;
        beta = std::min(score + delta, kValueInf);
        delta += delta / 2;
      } else {
        delta = 40;
        alpha = std::max(score - delta, -kValueInf);
        beta = std::min(score + delta, kValueInf);
        break;
      }

      if (++fail_count > 3) {
        alpha = -kValueInf;
        beta = kValueInf;
      }
    }

    if (stopped_) {
      break;
    }

    if (ss[0].pv_length > 0) {
      best_move = ss[0].pv_line[0];
    }

    int64_t elapsed_ms = std::max<int64_t>(tm_->ElapsedMs(), 1);

    std::string pv;
    for (int i = 0; i < ss[0].pv_length; ++i) {
      pv += ss[0].pv_line[i].ToString() + " ";
    }
    if (!pv.empty()) {
      pv.pop_back();
    }

    Info info;
    info.depth = depth;
    info.seldepth = seldepth_;
    info.score = score;
    info.nodes = nodes_;
    info.time_ms = elapsed_ms;
    info.nps = (nodes_ * 1000) / elapsed_ms;
    info.hashfull = tt_.Hashfull();
    info.pv = pv;

    std::cout << info << std::endl;
  }

  std::cout << "bestmove " << best_move.ToString() << std::endl;
}

void Worker::Search(const ChessBoard& board, const SearchLimits& limits) {
  board_ = board;
  tm_ = std::make_unique<TimeManager>(std::move(limits), board_.SideToMove());

  nodes_ = 0;
  seldepth_ = 0;
  stopped_ = false;

  IterativeDeepening(limits.depth_limit);
}

}  // namespace punch
