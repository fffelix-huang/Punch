# Punch

Punch is a high-performance, bitboard-based UCI chess engine written in C++. It is designed for tactical efficiency and a lean, scalable search architecture. Punch is provided under the MIT license.

## Version History

| Version | Estimated Elo | Release Notes |
| :--- | :--- | :--- |
| **v1.0** | ~2220 | Initial release. |

## Features

- Search
  - Iterative Deepening
  - Alpha-Beta Pruning
  - Quiescence Search
  - Aspiration Windows
  - Transposition Table (TT)
  - Null Move Pruning (NMP)
  - Reverse Futility Pruning (RFP)
  - Late Move Reductions (LMR)
  - Late Move Pruning (LMP)
  - Futility Pruning
  - Mate Distance Pruning
- Evaluation
  - Tapered Evaluation
  - PeSTO Piece-Square Tables
  - Passed Pawn Detection
  - King Zone Attack Bonus
  - Rook on Open File Bonus
  - Material Imbalance Weighting
- Move Ordering
  - TT Move
  - Most Valuable Victim - Least Valuable Attacker (MVV-LVA)
  - Static Exchange Evaluation (SEE)
  - Killer Move Heuristic
  - History Heuristic

## Building

Punch uses the Meson build system but provides a `Makefile` for a streamlined build process.

```bash
make
```

The resulting binary will be created in the project root as `./punch`.
