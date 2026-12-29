#include <string.h>

#include "terrain_piece.h"

#define STRETCH_MARK '+'

static i32 ground_level(const PieceShape *shape, i32 column)
{
    i32 row = shape->height - 1;
    while (row > 0 && shape->cells[row - 1][column] == SYMBOL_GROUND)
        row--;
    return shape->height - 1 - row;
}

static bool is_open_pit(const PieceShape *shape, i32 column)
{
    char symbol = shape->cells[shape->height - 1][column];
    return symbol == SYMBOL_EMPTY || symbol == SYMBOL_SPIKE_PIT || symbol == SYMBOL_CLOUD;
}

static i32 count_rows(const char *const *rows)
{
    i32 count = 0;
    while (count < PIECE_MAX_ROWS && rows[count])
        count++;
    return count;
}

static bool append_column(PieceShape *shape, const char *const *rows, i32 source, i32 copies)
{
    if (shape->width + copies > PIECE_MAX_WIDTH)
        return false;
    for (i32 row = 0; row < shape->height; row++)
        memset(&shape->cells[row][shape->width], rows[row][source], (size_t)copies);
    shape->width += copies;
    return true;
}

bool piece_shape_from_rows(PieceShape *shape, const char *const *rows, const char *stretch_columns,
                           i32 stretch)
{
    *shape = (PieceShape){.height = count_rows(rows)};
    if (shape->height == 0)
        return false;
    size_t source_width = strlen(rows[0]);
    for (i32 row = 1; row < shape->height; row++)
        if (strlen(rows[row]) != source_width)
            return false;
    if (stretch_columns && strlen(stretch_columns) != source_width)
        return false;
    for (i32 source = 0; source < (i32)source_width; source++)
    {
        bool stretched = stretch_columns && stretch_columns[source] == STRETCH_MARK;
        if (!append_column(shape, rows, source, stretched ? 1 + stretch : 1))
            return false;
    }
    shape->entry_level = ground_level(shape, 0);
    shape->exit_level = ground_level(shape, shape->width - 1);
    return true;
}

void piece_shape_flip(PieceShape *shape)
{
    for (i32 row = 0; row < shape->height; row++)
        for (i32 left = 0, right = shape->width - 1; left < right; left++, right--)
        {
            char symbol = shape->cells[row][left];
            shape->cells[row][left] = shape->cells[row][right];
            shape->cells[row][right] = symbol;
        }
    i32 entry_level = shape->entry_level;
    shape->entry_level = shape->exit_level;
    shape->exit_level = entry_level;
}

bool piece_shape_fits_jump(const PieceShape *shape, JumpLimits limits)
{
    i32 gap = 0;
    i32 level = shape->entry_level;
    for (i32 column = 0; column < shape->width; column++)
    {
        if (is_open_pit(shape, column))
        {
            if (++gap > limits.gap_tiles)
                return false;
            continue;
        }
        i32 next_level = ground_level(shape, column);
        i32 step = next_level > level ? next_level - level : level - next_level;
        if (step > limits.rise_tiles)
            return false;
        gap = 0;
        level = next_level;
    }
    return true;
}
