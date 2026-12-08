#ifndef CALDERA_GRID_H
#define CALDERA_GRID_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A spreadsheet grid. Columns are letters (A, B, …) and rows are 1-based,
 * so the top-left cell is "A1". Returned strings belong to the grid. */
typedef struct CalderaGrid CalderaGrid;

CalderaGrid *caldera_grid_new(size_t columns, size_t rows);
void caldera_grid_free(CalderaGrid *grid);

size_t caldera_grid_columns(const CalderaGrid *grid);
size_t caldera_grid_rows(const CalderaGrid *grid);

const char *caldera_grid_column_label(const CalderaGrid *grid, size_t column);
const char *caldera_grid_row_label(const CalderaGrid *grid, size_t row);
const char *caldera_grid_cell(const CalderaGrid *grid, size_t column, size_t row);

#ifdef __cplusplus
}
#endif

#endif
