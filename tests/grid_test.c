#include "grid.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void expect(int condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "fail: %s\n", message);
        failures++;
    }
}

int main(void) {
    CalderaGrid *grid = caldera_grid_new(8, 12);
    expect(grid != NULL, "grid allocates");
    expect(caldera_grid_columns(grid) == 8, "eight columns");
    expect(caldera_grid_rows(grid) == 12, "twelve rows");
    expect(strcmp(caldera_grid_column_label(grid, 0), "A") == 0, "first column is A");
    expect(strcmp(caldera_grid_column_label(grid, 7), "H") == 0, "eighth column is H");
    expect(strcmp(caldera_grid_row_label(grid, 0), "1") == 0, "first row is 1");
    expect(strcmp(caldera_grid_cell(grid, 0, 0), "A1") == 0, "top-left cell");
    expect(strcmp(caldera_grid_cell(grid, 1, 0), "B1") == 0, "cell B1");
    expect(strcmp(caldera_grid_cell(grid, 0, 1), "A2") == 0, "cell A2");
    expect(strcmp(caldera_grid_cell(grid, 7, 11), "H12") == 0, "bottom-right cell");
    expect(caldera_grid_cell(grid, 8, 0) == NULL, "column out of range");
    expect(caldera_grid_cell(grid, 0, 12) == NULL, "row out of range");
    caldera_grid_free(grid);

    CalderaGrid *wide = caldera_grid_new(27, 1);
    expect(wide != NULL, "wide grid allocates");
    expect(strcmp(caldera_grid_column_label(wide, 25), "Z") == 0, "column Z");
    expect(strcmp(caldera_grid_column_label(wide, 26), "AA") == 0, "column AA");
    expect(strcmp(caldera_grid_cell(wide, 26, 0), "AA1") == 0, "cell AA1");
    caldera_grid_free(wide);

    expect(caldera_grid_new(0, 4) == NULL, "zero columns rejected");
    expect(caldera_grid_new(4, 0) == NULL, "zero rows rejected");
    caldera_grid_free(NULL);
    expect(caldera_grid_columns(NULL) == 0, "null grid has no columns");

    if (failures != 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
