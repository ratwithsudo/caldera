#include "grid.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct CalderaGrid {
    size_t columns;
    size_t rows;
    char **column_labels;
    char **row_labels;
    char **cells;
};

static char *column_label(size_t index) {
    char reversed[16];
    size_t length = 0;

    do {
        reversed[length++] = (char)('A' + (index % 26));
        if (index < 26) {
            break;
        }
        index = index / 26 - 1;
    } while (length < sizeof reversed);

    char *text = malloc(length + 1);
    if (text == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < length; i++) {
        text[i] = reversed[length - 1 - i];
    }
    text[length] = '\0';
    return text;
}

static char *duplicate_printf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    int length = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (length < 0) {
        return NULL;
    }

    char *text = malloc((size_t)length + 1);
    if (text == NULL) {
        return NULL;
    }
    va_start(args, format);
    vsnprintf(text, (size_t)length + 1, format, args);
    va_end(args);
    return text;
}

CalderaGrid *caldera_grid_new(size_t columns, size_t rows) {
    if (columns == 0 || rows == 0 || rows > SIZE_MAX / columns) {
        return NULL;
    }

    CalderaGrid *grid = calloc(1, sizeof *grid);
    if (grid == NULL) {
        return NULL;
    }
    grid->columns = columns;
    grid->rows = rows;
    grid->column_labels = calloc(columns, sizeof *grid->column_labels);
    grid->row_labels = calloc(rows, sizeof *grid->row_labels);
    grid->cells = calloc(columns * rows, sizeof *grid->cells);
    if (grid->column_labels == NULL || grid->row_labels == NULL || grid->cells == NULL) {
        caldera_grid_free(grid);
        return NULL;
    }

    for (size_t column = 0; column < columns; column++) {
        grid->column_labels[column] = column_label(column);
        if (grid->column_labels[column] == NULL) {
            caldera_grid_free(grid);
            return NULL;
        }
    }
    for (size_t row = 0; row < rows; row++) {
        grid->row_labels[row] = duplicate_printf("%zu", row + 1);
        if (grid->row_labels[row] == NULL) {
            caldera_grid_free(grid);
            return NULL;
        }
    }
    for (size_t row = 0; row < rows; row++) {
        for (size_t column = 0; column < columns; column++) {
            char *cell = duplicate_printf("%s%s", grid->column_labels[column], grid->row_labels[row]);
            grid->cells[row * columns + column] = cell;
            if (cell == NULL) {
                caldera_grid_free(grid);
                return NULL;
            }
        }
    }
    return grid;
}

void caldera_grid_free(CalderaGrid *grid) {
    if (grid == NULL) {
        return;
    }
    if (grid->column_labels != NULL) {
        for (size_t column = 0; column < grid->columns; column++) {
            free(grid->column_labels[column]);
        }
    }
    if (grid->row_labels != NULL) {
        for (size_t row = 0; row < grid->rows; row++) {
            free(grid->row_labels[row]);
        }
    }
    if (grid->cells != NULL) {
        for (size_t i = 0; i < grid->columns * grid->rows; i++) {
            free(grid->cells[i]);
        }
    }
    free(grid->column_labels);
    free(grid->row_labels);
    free(grid->cells);
    free(grid);
}

size_t caldera_grid_columns(const CalderaGrid *grid) {
    return grid == NULL ? 0 : grid->columns;
}

size_t caldera_grid_rows(const CalderaGrid *grid) {
    return grid == NULL ? 0 : grid->rows;
}

const char *caldera_grid_column_label(const CalderaGrid *grid, size_t column) {
    if (grid == NULL || column >= grid->columns) {
        return NULL;
    }
    return grid->column_labels[column];
}

const char *caldera_grid_row_label(const CalderaGrid *grid, size_t row) {
    if (grid == NULL || row >= grid->rows) {
        return NULL;
    }
    return grid->row_labels[row];
}

const char *caldera_grid_cell(const CalderaGrid *grid, size_t column, size_t row) {
    if (grid == NULL || column >= grid->columns || row >= grid->rows) {
        return NULL;
    }
    return grid->cells[row * grid->columns + column];
}
