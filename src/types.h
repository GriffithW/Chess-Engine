#pragma once
#include <cstdint>

using Bitboard = std::uint64_t;

enum { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, WHITE, BLACK };

enum CastlingRights { WK_CASTLE = 1, WQ_CASTLE = 2, BK_CASTLE = 4, BQ_CASTLE = 8 };

enum Direction { NORTH, SOUTH, EAST, WEST, NORTHEAST, NORTHWEST, SOUTHEAST, SOUTHWEST };
