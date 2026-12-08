#ifndef CALDERA_GRID_MODEL_H
#define CALDERA_GRID_MODEL_H

#include "grid.h"

#include <QObject>
#include <QString>

class GridModel : public QObject {
    Q_OBJECT
    Q_PROPERTY(int columns READ columns NOTIFY columnsChanged)
    Q_PROPERTY(int rows READ rows NOTIFY rowsChanged)

public:
    explicit GridModel(QObject *parent = nullptr);
    ~GridModel() override;

    int columns() const;
    int rows() const;

    Q_INVOKABLE void resize(int columns, int rows);
    Q_INVOKABLE QString columnLabel(int column) const;
    Q_INVOKABLE QString rowLabel(int row) const;
    Q_INVOKABLE QString cell(int column, int row) const;

signals:
    void columnsChanged();
    void rowsChanged();

private:
    CalderaGrid *m_grid = nullptr;
};

#endif
