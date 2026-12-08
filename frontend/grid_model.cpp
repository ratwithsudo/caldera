#include "grid_model.h"

GridModel::GridModel(QObject *parent) : QObject(parent), m_grid(caldera_grid_new(8, 8)) {}

GridModel::~GridModel() {
    caldera_grid_free(m_grid);
}

int GridModel::columns() const {
    return static_cast<int>(caldera_grid_columns(m_grid));
}

int GridModel::rows() const {
    return static_cast<int>(caldera_grid_rows(m_grid));
}

void GridModel::resize(int columns, int rows) {
    if (columns < 1 || rows < 1) {
        return;
    }
    const auto nextColumns = static_cast<size_t>(columns);
    const auto nextRows = static_cast<size_t>(rows);
    if (m_grid != nullptr && caldera_grid_columns(m_grid) == nextColumns && caldera_grid_rows(m_grid) == nextRows) {
        return;
    }

    CalderaGrid *next = caldera_grid_new(nextColumns, nextRows);
    if (next == nullptr) {
        return;
    }
    caldera_grid_free(m_grid);
    m_grid = next;
    emit columnsChanged();
    emit rowsChanged();
}

QString GridModel::columnLabel(int column) const {
    if (column < 0) {
        return {};
    }
    const char *label = caldera_grid_column_label(m_grid, static_cast<size_t>(column));
    return label == nullptr ? QString() : QString::fromUtf8(label);
}

QString GridModel::rowLabel(int row) const {
    if (row < 0) {
        return {};
    }
    const char *label = caldera_grid_row_label(m_grid, static_cast<size_t>(row));
    return label == nullptr ? QString() : QString::fromUtf8(label);
}

QString GridModel::cell(int column, int row) const {
    if (column < 0 || row < 0) {
        return {};
    }
    const char *text = caldera_grid_cell(m_grid, static_cast<size_t>(column), static_cast<size_t>(row));
    return text == nullptr ? QString() : QString::fromUtf8(text);
}
