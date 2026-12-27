#pragma once

#include <QColor>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QVector>

#include "tabmodel.h"

class Backend;

class TabCanvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QObject *tabBackend READ tabBackend WRITE setTabBackend NOTIFY tabBackendChanged)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor foregroundColor READ foregroundColor WRITE setForegroundColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor accentForegroundColor READ accentForegroundColor WRITE setAccentForegroundColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor mutedColor READ mutedColor WRITE setMutedColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY paletteChanged)
    Q_PROPERTY(bool lightTheme READ lightTheme WRITE setLightTheme NOTIFY paletteChanged)
    Q_PROPERTY(qreal viewportY READ viewportY WRITE setViewportY NOTIFY viewportChanged)
    Q_PROPERTY(qreal viewportHeight READ viewportHeight WRITE setViewportHeight NOTIFY viewportChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentHeightChanged)

public:
    explicit TabCanvas(QQuickItem *parent = nullptr);

    QObject *tabBackend() const;
    void setTabBackend(QObject *obj);

    QColor backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(const QColor &color);
    QColor foregroundColor() const { return m_foregroundColor; }
    void setForegroundColor(const QColor &color);
    QColor accentColor() const { return m_accentColor; }
    void setAccentColor(const QColor &color);
    QColor accentForegroundColor() const { return m_accentForegroundColor; }
    void setAccentForegroundColor(const QColor &color);
    QColor mutedColor() const { return m_mutedColor; }
    void setMutedColor(const QColor &color);
    QColor borderColor() const { return m_borderColor; }
    void setBorderColor(const QColor &color);
    bool lightTheme() const { return m_lightTheme; }
    void setLightTheme(bool light);

    qreal viewportY() const { return m_viewportY; }
    void setViewportY(qreal y);
    qreal viewportHeight() const { return m_viewportHeight; }
    void setViewportHeight(qreal h);
    qreal contentHeight() const { return m_contentHeight; }

    void paint(QPainter *painter) override;

signals:
    void tabBackendChanged();
    void paletteChanged();
    void viewportChanged();
    void contentHeightChanged();
    void playheadRowChanged(qreal rowTop, qreal rowBottom);

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;

private:
    struct BeatLayout {
        qreal x = 0.0;
        qreal width = 0.0;
    };

    struct MeasureLayout {
        int measureIndex = 0;
        int rowIndex = 0;
        QRectF rect;
        qreal contentLeft = 0.0;
        bool showTimeSig = false;
        bool showTempo = false;
        QVector<BeatLayout> beats;
    };

    struct RowLayout {
        qreal y = 0.0;
        qreal staffTop = 0.0;
        qreal staffBottom = 0.0;
        qreal height = 0.0;
        int firstMeasure = 0;
        int lastMeasure = -1;
    };

    struct HitResult {
        int measureIndex = -1;
        int beatIndex = 0;
        int stringIndex = 0;
    };

    const Track *activeTrack() const;
    int stringCount(const Track &track) const;
    void relayout();
    void emitPlayheadRow();
    void emitCursorRow();
    HitResult hitTest(const QPointF &pos) const;
    int nearestMeasureAt(const QPointF &pos) const;

    void drawRow(QPainter *painter, const Track &track, const RowLayout &row);
    void drawClef(QPainter *painter, const Track &track, const RowLayout &row, int numStrings);
    void drawMeasure(QPainter *painter, const Track &track, const MeasureLayout &ml, const RowLayout &row, int numStrings);
    void drawRhythm(QPainter *painter, const Measure &measure, const MeasureLayout &ml, const RowLayout &row);
    void drawRest(QPainter *painter, int duration, qreal x, qreal staffCenterY);

    Backend *m_backend = nullptr;
    QColor m_backgroundColor = QColor(QStringLiteral("#1e1e2e"));
    QColor m_foregroundColor = QColor(QStringLiteral("#cdd6f4"));
    QColor m_accentColor = QColor(QStringLiteral("#89b4fa"));
    QColor m_accentForegroundColor = QColor(QStringLiteral("#11111b"));
    QColor m_mutedColor = QColor(QStringLiteral("#a6adc8"));
    QColor m_borderColor = QColor(QStringLiteral("#45475a"));
    bool m_lightTheme = false;

    qreal m_viewportY = 0.0;
    qreal m_viewportHeight = 600.0;
    qreal m_contentHeight = 200.0;

    QVector<RowLayout> m_rows;
    QVector<MeasureLayout> m_measures;

    bool m_mousePressed = false;
    bool m_draggingLoop = false;
    QPointF m_pressPos;
    int m_pressMeasure = -1;
    int m_pressBeat = 0;
    int m_pressString = 0;
    int m_dragHoverMeasure = -1;
    int m_loopAnchorMeasure = -1;
};
