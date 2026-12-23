#include <stddef.h>

#include "terrain_piece.h"

#define CASTLE (1u << ARENA_THEME_CASTLE)
#define WILDS (1u << ARENA_THEME_WILDS)
#define MINES (1u << ARENA_THEME_MINES)
#define CLOUDS (1u << ARENA_THEME_CLOUDS)
#define SPIKED (CASTLE | MINES)
#define GROUNDED (CASTLE | WILDS | MINES)
#define EVERYWHERE (GROUNDED | CLOUDS)

static const TerrainPiece PIECES[] = {
    {"flat ground", PIECE_LINK, EVERYWHERE, 1, true, 3,
     ".+..",
     {"####"}},

    {"open duel", PIECE_DUEL_HALF, GROUNDED, 1, true, 2,
     "+......",
     {"#######"}},

    {"duel under a platform", PIECE_DUEL_HALF, GROUNDED, 1, true, 1,
     "+......+",
     {"......--",
      "........",
      "........",
      "########"}},

    {"duel between balconies", PIECE_DUEL_HALF, CASTLE | WILDS, 1, true, 1,
     "...+.....",
     {"..---....",
      ".........",
      ".........",
      "#########"}},

    {"duel in the great hall", PIECE_DUEL_HALF, CASTLE, 1, true, 1,
     "........+",
     {".......#.",
      ".....####",
      ".........",
      ".........",
      "#########"}},

    {"duel under the canopy", PIECE_DUEL_HALF, WILDS, 1, true, 1,
     "...+....+",
     {"......---",
      ".........",
      ".........",
      ".----....",
      ".........",
      ".........",
      "#########"}},

    {"duel in a cavern", PIECE_DUEL_HALF, MINES, 1, true, 2,
     "........+",
     {"@@@@.....",
      "@@.......",
      ".........",
      ".........",
      ".........",
      "#########"}},

    {"duel under a low vault", PIECE_DUEL_HALF, MINES, 1, true, 1,
     ".+.......",
     {"...@@@@@@",
      "....@@.@@",
      ".........",
      ".........",
      ".........",
      "#########"}},

    {"duel across a cloud", PIECE_DUEL_HALF, CLOUDS, 1, true, 1,
     "+.......",
     {"######~~"}},

    {"duel on crumbling islands", PIECE_DUEL_HALF, CLOUDS, 1, true, 1,
     ".......+....",
     {"###~~~####~~"}},

    {"duel between clouds", PIECE_DUEL_HALF, CLOUDS, 1, true, 1,
     "+.........",
     {".~~~......",
      "..........",
      "..........",
      "########~~"}},

    {"spike pit", PIECE_OBSTACLE, SPIKED, 1, false, 2,
     "...+....",
     {"###^^###"}},

    {"open pit", PIECE_OBSTACLE, WILDS, 1, false, 2,
     "...+....",
     {"###..###"}},

    {"low step", PIECE_OBSTACLE, EVERYWHERE, 1, true, 0,
     NULL,
     {"...###",
      "######"}},

    {"high step", PIECE_OBSTACLE, EVERYWHERE, 2, false, 0,
     NULL,
     {"...###",
      "...###",
      "######"}},

    {"cliff", PIECE_OBSTACLE, GROUNDED, 4, false, 0,
     NULL,
     {"....###",
      "....###",
      "....###",
      "#######"}},

    {"mound", PIECE_OBSTACLE, EVERYWHERE, 1, true, 3,
     "....+....",
     {"...###...",
      "#########"}},

    {"block", PIECE_OBSTACLE, GROUNDED, 2, false, 2,
     "....+....",
     {"...###...",
      "...###...",
      "#########"}},

    {"rampart", PIECE_OBSTACLE, SPIKED, 4, false, 2,
     ".....+.....",
     {"....###....",
      "....###....",
      "....###....",
      "###########"}},

    {"platform", PIECE_OBSTACLE, GROUNDED, 1, true, 3,
     "...+....",
     {"..----..",
      "........",
      "........",
      "########"}},

    {"platform above a spike pit", PIECE_OBSTACLE, SPIKED, 2, false, 1,
     "....+......",
     {"...-----...",
      "...........",
      "...........",
      "####^^^####"}},

    {"branch above a ravine", PIECE_OBSTACLE, WILDS, 2, false, 1,
     "....+......",
     {"...-----...",
      "...........",
      "...........",
      "####...####"}},

    {"twin spike pits", PIECE_OBSTACLE, SPIKED, 3, false, 1,
     "...+.............",
     {"###^^######^^^###"}},

    {"twin ravines", PIECE_OBSTACLE, WILDS, 3, false, 1,
     "...+.............",
     {"###..######...###"}},

    {"raised pillar between spikes", PIECE_OBSTACLE, SPIKED, 3, false, 0,
     NULL,
     {"......####......",
      "###^^^####^^^###"}},

    {"raised islet", PIECE_OBSTACLE, WILDS | CLOUDS, 3, false, 0,
     NULL,
     {"......####......",
      "###...####...###"}},

    {"leap to a ledge", PIECE_OBSTACLE, WILDS | CLOUDS, 3, false, 1,
     "....+....",
     {"......###",
      "###...###"}},

    {"wide spike pit", PIECE_OBSTACLE, SPIKED, 4, false, 0,
     NULL,
     {"####^^^^^####"}},

    {"wide ravine", PIECE_OBSTACLE, WILDS | CLOUDS, 4, false, 0,
     NULL,
     {"####.....####"}},

    {"stairs", PIECE_OBSTACLE, CASTLE | MINES, 1, true, 1,
     "...+......",
     {"......####",
      "...#######",
      "##########"}},

    {"terrace", PIECE_OBSTACLE, CASTLE, 2, false, 2,
     "......+......",
     {"....#####....",
      "..#########..",
      "#############"}},

    {"battlements", PIECE_OBSTACLE, CASTLE, 2, true, 1,
     "......+......",
     {"....#...#....",
      "..#########..",
      ".............",
      ".............",
      "#############"}},

    {"low gate", PIECE_OBSTACLE, CASTLE, 2, true, 2,
     "....+....",
     {"...@@@...",
      "...@@@...",
      ".........",
      ".........",
      "#########"}},

    {"broken drawbridge", PIECE_OBSTACLE, CASTLE, 3, false, 1,
     "......+......",
     {"###==^^^==###"}},

    {"double balcony", PIECE_OBSTACLE, CASTLE, 2, true, 1,
     "...+.........",
     {"......-----..",
      ".............",
      ".............",
      "..----.......",
      ".............",
      ".............",
      "#############"}},

    {"guarded gate", PIECE_OBSTACLE, CASTLE, 4, false, 0,
     NULL,
     {"......######......",
      "..................",
      "..................",
      "###^^^######^^^###"}},

    {"hill", PIECE_OBSTACLE, WILDS | CLOUDS, 1, true, 2,
     "......+.....",
     {".....###....",
      "..########..",
      "############"}},

    {"hollow", PIECE_OBSTACLE, WILDS | MINES, 1, false, 2,
     ".....+....",
     {"###....###",
      "##########"}},

    {"deep hollow", PIECE_OBSTACLE, WILDS | MINES, 2, false, 2,
     ".....+....",
     {"###....###",
      "###....###",
      "##########"}},

    {"branches", PIECE_OBSTACLE, WILDS, 2, true, 1,
     "...+......+...",
     {".....----.....",
      "..............",
      "..............",
      "..---....---..",
      "..............",
      "..............",
      "##############"}},

    {"hollow trunk", PIECE_OBSTACLE, WILDS, 2, true, 2,
     "....+....",
     {"..#####..",
      ".........",
      ".........",
      "#########"}},

    {"stump under a branch", PIECE_OBSTACLE, WILDS, 3, false, 0,
     NULL,
     {"......-----...",
      "..............",
      "..............",
      "...##.........",
      "...##.........",
      "##############"}},

    {"root bridge", PIECE_OBSTACLE, WILDS, 3, false, 0,
     NULL,
     {"###---...---###"}},

    {"canopy above twin ravines", PIECE_OBSTACLE, WILDS, 4, false, 0,
     NULL,
     {"......-----......",
      ".................",
      ".................",
      "###...#####...###"}},

    {"low tunnel", PIECE_OBSTACLE, MINES, 1, true, 4,
     "....+....",
     {"..@@@@@..",
      ".........",
      ".........",
      "#########"}},

    {"stalactites", PIECE_OBSTACLE, MINES, 1, true, 1,
     "......+......",
     {"..@@@@@@@@@..",
      "..@@.@@@.@@..",
      "..@....@..@..",
      ".............",
      ".............",
      ".............",
      "#############"}},

    {"tunnel over a hump", PIECE_OBSTACLE, MINES, 3, true, 2,
     "......+......",
     {"...@@@@@@@...",
      ".............",
      ".............",
      ".....###.....",
      "#############"}},

    {"scaffolding", PIECE_OBSTACLE, MINES, 2, true, 1,
     ".....+....",
     {"....----..",
      "..........",
      "..........",
      "..----....",
      "..........",
      "..........",
      "##########"}},

    {"spiked cavern", PIECE_OBSTACLE, MINES, 2, false, 1,
     ".....+......",
     {"..@@@@@@@@..",
      "...@@..@@...",
      "............",
      "............",
      "............",
      "............",
      "............",
      "####^^^#####"}},

    {"broken rails", PIECE_OBSTACLE, MINES, 3, false, 1,
     "......+......",
     {"###==^^^==###"}},

    {"pillared shaft", PIECE_OBSTACLE, MINES, 4, false, 0,
     NULL,
     {"......-----......",
      ".................",
      ".................",
      "###^^^#####^^^###"}},

    {"cloud bridge", PIECE_OBSTACLE, CLOUDS, 1, true, 2,
     "....+....",
     {"###~~~###"}},

    {"cloud perch", PIECE_OBSTACLE, CLOUDS, 1, true, 2,
     "...+....",
     {"..~~~~..",
      "........",
      "........",
      "########"}},

    {"cloud stairs", PIECE_OBSTACLE, CLOUDS, 2, true, 1,
     "...+........",
     {"......~~~~..",
      "............",
      "............",
      "..~~~.......",
      "............",
      "............",
      "############"}},

    {"drifting cloud", PIECE_OBSTACLE, CLOUDS, 2, false, 0,
     NULL,
     {"####.~~.####"}},

    {"twin cloud bridges", PIECE_OBSTACLE, CLOUDS, 3, true, 0,
     NULL,
     {"###~~~~####~~~~###"}},

    {"cloud above the void", PIECE_OBSTACLE, CLOUDS, 3, false, 0,
     NULL,
     {"...~~~~...",
      "..........",
      "..........",
      "###....###"}},

    {"crumbling islet", PIECE_OBSTACLE, CLOUDS, 4, false, 0,
     NULL,
     {".......####.......",
      "###..~~####~~..###"}},
};

i32 terrain_piece_count(void)
{
    return (i32)(sizeof(PIECES) / sizeof(PIECES[0]));
}

const TerrainPiece *terrain_piece_at(i32 index)
{
    return index >= 0 && index < terrain_piece_count() ? &PIECES[index] : NULL;
}
