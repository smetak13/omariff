#include "tabcanvas.h"
#include "backend.h"

#include <QFont>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>
#include <array>

namespace {

constexpr qreal kPagePaddingX = 24.0;
constexpr qreal kPagePaddingTop = 20.0;
constexpr qreal kPagePaddingBottom = 36.0;
constexpr qreal kStringSpacing = 17.0;
constexpr qreal kHeaderHeight = 60.0;
constexpr qreal kRhythmHeight = 42.0;
constexpr qreal kRowGap = 24.0;
constexpr qreal kClefWidth = 38.0;
constexpr qreal kTimeSigWidth = 24.0;
constexpr qreal kMeasurePadLeft = 14.0;
constexpr qreal kMeasurePadRight = 14.0;
constexpr qreal kMinMeasureWidth = 104.0;
constexpr qreal kDragThreshold = 8.0;

constexpr std::array<const char *, 6> kDrumLaneLabels = {
    "CR", "RD", "HH", "SN", "TM", "KK"
};

constexpr std::array<const char *, 12> kPitchNames = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

qreal beatBaseWidth(const Beat &beat) {
    qreal w = 34.0;
    switch (beat.duration) {
    case 1: w = 74.0; break;
    case 2: w = 54.0; break;
    case 4: w = 40.0; break;
    case 8: w = 31.0; break;
    case 16: w = 25.0; break;
    case 32: w = 22.0; break;
    default: w = 34.0; break;
    }
    if (beat.dotted)
        w *= 1.18;
    if (beat.tuplet == 3)
        w *= 0.88;
    return w;
}

double beatDurationUnits(const Beat &beat) {
    const int dur = beat.duration > 0 ? beat.duration : 4;
    double units = 4.0 / static_cast<double>(dur);
    if (beat.dotted)
        units *= 1.5;
    if (beat.tuplet == 3)
        units *= (2.0 / 3.0);
    return units;
}

int beamCountForDuration(int duration) {
    if (duration >= 32)
        return 3;
    if (duration >= 16)
        return 2;
    if (duration >= 8)
        return 1;
    return 0;
}

QString pitchClassLabel(int midiNote) {
    const int clamped = std::clamp(midiNote, 0, 127);
    return QString::fromLatin1(kPitchNames[static_cast<size_t>(clamped % 12)]);
}

QString drumSymbolForNote(const Note &note) {
    if (note.string <= 2) {
        if (note.string == 2 && note.fret == 46)
            return QStringLiteral("⊗");
        return QStringLiteral("×");
    }
    return QStringLiteral("●");
}

const Note *findNoteOnString(const Beat &beat, int stringIndex) {
    for (const Note &n : beat.notes) {
        if (n.string == stringIndex)
            return &n;
    }
    return nullptr;
}

QString bendLabelForValue(int bendValue) {
    if (bendValue <= 0)
        return QStringLiteral("full");
    if (bendValue <= 35)
        return QStringLiteral("1/4");
    if (bendValue <= 75)
        return QStringLiteral("1/2");
    if (bendValue <= 125)
        return QStringLiteral("full");
    if (bendValue <= 175)
        return QStringLiteral("1½");
    return QStringLiteral("2");
}

void drawVibratoWave(QPainter *painter, qreal x1, qreal x2, qreal y, const QColor &color) {
    const qreal span = std::max<qreal>(14.0, x2 - x1);
    const qreal step = 3.5;
    QPainterPath wave;
    wave.moveTo(x1, y);
    qreal x = x1;
    bool up = true;
    while (x + step <= x1 + span) {
        const qreal nextX = x + step;
        const qreal midX = (x + nextX) * 0.5;
        const qreal ctrlY = up ? (y - 3.2) : (y + 3.2);
        wave.quadTo(midX, ctrlY, nextX, y);
        x = nextX;
        up = !up;
    }
    painter->setPen(QPen(color, 1.15));
    painter->drawPath(wave);
}

}

TabCanvas::TabCanvas(QQuickItem *parent)
    : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setOpaquePainting(false);
    setAcceptedMouseButtons(Qt::LeftButton);
    setImplicitHeight(m_contentHeight);
}

QObject *TabCanvas::tabBackend() const {
    return m_backend;
}

void TabCanvas::setTabBackend(QObject *obj) {
    auto *next = qobject_cast<Backend *>(obj);
    if (m_backend == next)
        return;
    if (m_backend)
        disconnect(m_backend, nullptr, this, nullptr);
    m_backend = next;
    if (m_backend) {
        connect(m_backend, &Backend::currentTabChanged, this, [this]() {
            m_loopAnchorMeasure = -1;
            relayout();
            update();
        });
        connect(m_backend, &Backend::activeTrackIndexChanged, this, [this]() {
            m_loopAnchorMeasure = -1;
            relayout();
            update();
        });
        connect(m_backend, &Backend::documentRevisionChanged, this, [this]() {
            relayout();
            update();
        });
        connect(m_backend, &Backend::playheadChanged, this, [this]() {
            emitPlayheadRow();
            update();
        });
        connect(m_backend, &Backend::loopChanged, this, [this]() {
            update();
        });
        connect(m_backend, &Backend::transposeChanged, this, [this]() {
            update();
        });
        connect(m_backend, &Backend::editModeChanged, this, [this]() {
            emitCursorRow();
            update();
        });
        connect(m_backend, &Backend::editorCursorChanged, this, [this]() {
            emitCursorRow();
            update();
        });
    }
    emit tabBackendChanged();
    relayout();
    update();
}

void TabCanvas::setBackgroundColor(const QColor &color) {
    if (m_backgroundColor == color)
        return;
    m_backgroundColor = color;
    emit paletteChanged();
    update();
}

void TabCanvas::setForegroundColor(const QColor &color) {
    if (m_foregroundColor == color)
        return;
    m_foregroundColor = color;
    emit paletteChanged();
    update();
}

void TabCanvas::setAccentColor(const QColor &color) {
    if (m_accentColor == color)
        return;
    m_accentColor = color;
    emit paletteChanged();
    update();
}

void TabCanvas::setAccentForegroundColor(const QColor &color) {
    if (m_accentForegroundColor == color)
        return;
    m_accentForegroundColor = color;
    emit paletteChanged();
    update();
}

void TabCanvas::setMutedColor(const QColor &color) {
    if (m_mutedColor == color)
        return;
    m_mutedColor = color;
    emit paletteChanged();
    update();
}

void TabCanvas::setBorderColor(const QColor &color) {
    if (m_borderColor == color)
        return;
    m_borderColor = color;
    emit paletteChanged();
    update();
}

void TabCanvas::setLightTheme(bool light) {
    if (m_lightTheme == light)
        return;
    m_lightTheme = light;
    emit paletteChanged();
    update();
}

void TabCanvas::setViewportY(qreal y) {
    if (qFuzzyCompare(m_viewportY, y))
        return;
    m_viewportY = y;
    emit viewportChanged();
    update();
}

void TabCanvas::setViewportHeight(qreal h) {
    if (qFuzzyCompare(m_viewportHeight, h))
        return;
    m_viewportHeight = h;
    emit viewportChanged();
    update();
}

const Track *TabCanvas::activeTrack() const {
    if (!m_backend || !m_backend->hasCurrentTab())
        return nullptr;
    const TabDocument &doc = m_backend->currentDocument();
    const int idx = m_backend->activeTrackIndex();
    if (idx < 0 || idx >= doc.tracks.size())
        return nullptr;
    return &doc.tracks[idx];
}

int TabCanvas::stringCount(const Track &track) const {
    if (track.isDrums)
        return 6;
    if (track.tuning.isEmpty())
        return 6;
    return std::clamp(static_cast<int>(track.tuning.size()), 4, 8);
}

void TabCanvas::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (!qFuzzyCompare(newGeometry.width(), oldGeometry.width())) {
        relayout();
        update();
    }
}

void TabCanvas::relayout() {
    m_rows.clear();
    m_measures.clear();

    const Track *track = activeTrack();
    if (!track || track->measures.isEmpty() || width() <= 0.0) {
        const qreal emptyHeight = 220.0;
        if (!qFuzzyCompare(m_contentHeight, emptyHeight)) {
            m_contentHeight = emptyHeight;
            setImplicitHeight(m_contentHeight);
            emit contentHeightChanged();
        }
        return;
    }

    const int numStrings = stringCount(*track);
    const qreal staffHeight = (numStrings - 1) * kStringSpacing;
    const qreal rowHeight = kHeaderHeight + staffHeight + kRhythmHeight;
    const qreal availWidth = std::max(260.0, width() - 2.0 * kPagePaddingX - kClefWidth);

    const int measureCount = static_cast<int>(track->measures.size());
    QVector<qreal> idealWidths;
    QVector<bool> showTimeSigs;
    QVector<bool> showTempos;
    idealWidths.reserve(measureCount);
    showTimeSigs.reserve(measureCount);
    showTempos.reserve(measureCount);

    for (int i = 0; i < measureCount; ++i) {
        const Measure &m = track->measures[i];
        const bool showTimeSig = (i == 0)
            || (m.timeSigNum != track->measures[i - 1].timeSigNum)
            || (m.timeSigDen != track->measures[i - 1].timeSigDen);
        const bool showTempo = (i == 0) || (m.tempo != track->measures[i - 1].tempo);
        showTimeSigs.append(showTimeSig);
        showTempos.append(showTempo);

        qreal beatsW = 0.0;
        if (m.beats.isEmpty()) {
            beatsW = 72.0;
        } else {
            for (const Beat &b : m.beats)
                beatsW += beatBaseWidth(b);
        }
        qreal total = kMeasurePadLeft + kMeasurePadRight + beatsW
            + (showTimeSig ? kTimeSigWidth : 0.0)
            + (m.repeatOpen ? 10.0 : 0.0)
            + (m.repeatClose > 0 ? 10.0 : 0.0);
        idealWidths.append(std::max(kMinMeasureWidth, total));
    }

    m_measures.resize(measureCount);

    qreal cursorY = kPagePaddingTop;
    int start = 0;
    while (start < measureCount) {
        int end = start;
        qreal rowIdeal = 0.0;
        while (end < measureCount) {
            const qreal nextW = idealWidths[end];
            if (end > start && rowIdeal + nextW > availWidth)
                break;
            rowIdeal += nextW;
            ++end;
        }

        const bool isLastRow = (end == measureCount);
        const bool shouldJustify = !isLastRow || (rowIdeal > availWidth * 0.68) || (end - start == 1 && rowIdeal > availWidth);
        const qreal scale = shouldJustify && rowIdeal > 0.0
            ? (availWidth / rowIdeal)
            : 1.0;

        RowLayout row;
        row.y = cursorY;
        row.staffTop = cursorY + kHeaderHeight;
        row.staffBottom = row.staffTop + staffHeight;
        row.height = rowHeight;
        row.firstMeasure = start;
        row.lastMeasure = end - 1;
        const int rowIndex = static_cast<int>(m_rows.size());
        m_rows.append(row);

        qreal cursorX = kPagePaddingX + kClefWidth;
        for (int mi = start; mi < end; ++mi) {
            const qreal w = idealWidths[mi] * scale;
            MeasureLayout &ml = m_measures[mi];
            ml.measureIndex = mi;
            ml.rowIndex = rowIndex;
            ml.rect = QRectF(cursorX, row.y, w, row.height);
            ml.showTimeSig = showTimeSigs[mi];
            ml.showTempo = showTempos[mi];
            const Measure &m = track->measures[mi];
            ml.contentLeft = cursorX + kMeasurePadLeft
                + (ml.showTimeSig ? kTimeSigWidth : 0.0)
                + (m.repeatOpen ? 10.0 : 0.0);

            const qreal contentW = std::max(24.0, (cursorX + w - kMeasurePadRight - (m.repeatClose > 0 ? 10.0 : 0.0)) - ml.contentLeft);
            ml.beats.clear();
            if (!m.beats.isEmpty()) {
                qreal totalBeatIdeal = 0.0;
                for (const Beat &b : m.beats)
                    totalBeatIdeal += beatBaseWidth(b);
                qreal bx = ml.contentLeft;
                ml.beats.reserve(m.beats.size());
                for (const Beat &b : m.beats) {
                    const qreal bw = totalBeatIdeal > 0.0
                        ? (beatBaseWidth(b) / totalBeatIdeal) * contentW
                        : (contentW / static_cast<qreal>(m.beats.size()));
                    ml.beats.append(BeatLayout{bx + bw * 0.5, bw});
                    bx += bw;
                }
            }

            cursorX += w;
        }

        cursorY += rowHeight + kRowGap;
        start = end;
    }

    const qreal newHeight = std::max(220.0, cursorY - kRowGap + kPagePaddingBottom);
    if (!qFuzzyCompare(m_contentHeight, newHeight)) {
        m_contentHeight = newHeight;
        setImplicitHeight(m_contentHeight);
        emit contentHeightChanged();
    }
}

void TabCanvas::emitPlayheadRow() {
    if (!m_backend)
        return;
    const int mi = m_backend->playheadMeasure();
    if (mi < 0 || mi >= m_measures.size())
        return;
    const int ri = m_measures[mi].rowIndex;
    if (ri < 0 || ri >= m_rows.size())
        return;
    const RowLayout &row = m_rows[ri];
    emit playheadRowChanged(row.y, row.y + row.height);
}

void TabCanvas::emitCursorRow() {
    if (!m_backend || !m_backend->editMode())
        return;
    const int mi = m_backend->cursorMeasure();
    if (mi < 0 || mi >= m_measures.size())
        return;
    const int ri = m_measures[mi].rowIndex;
    if (ri < 0 || ri >= m_rows.size())
        return;
    const RowLayout &row = m_rows[ri];
    emit playheadRowChanged(row.y, row.y + row.height);
}

TabCanvas::HitResult TabCanvas::hitTest(const QPointF &pos) const {
    const Track *track = activeTrack();
    const int numStrings = track ? stringCount(*track) : 6;
    for (const MeasureLayout &ml : m_measures) {
        if (pos.y() >= ml.rect.top() - 8.0 && pos.y() <= ml.rect.bottom() + 8.0
            && pos.x() >= ml.rect.left() && pos.x() <= ml.rect.right()) {
            int bestBeat = 0;
            qreal bestDist = 1e9;
            for (int bi = 0; bi < ml.beats.size(); ++bi) {
                const qreal dist = std::abs(pos.x() - ml.beats[bi].x);
                if (dist < bestDist) {
                    bestDist = dist;
                    bestBeat = bi;
                }
            }
            int bestString = 0;
            if (ml.rowIndex >= 0 && ml.rowIndex < m_rows.size()) {
                const qreal raw = (pos.y() - m_rows[ml.rowIndex].staffTop) / kStringSpacing;
                bestString = std::clamp(qRound(raw), 0, numStrings - 1);
            }
            return HitResult{ml.measureIndex, bestBeat, bestString};
        }
    }
    return HitResult{-1, 0, 0};
}

int TabCanvas::nearestMeasureAt(const QPointF &pos) const {
    if (m_measures.isEmpty())
        return -1;

    int bestRow = -1;
    qreal bestRowDist = 1e12;
    for (int ri = 0; ri < m_rows.size(); ++ri) {
        const RowLayout &row = m_rows[ri];
        qreal dist = 0.0;
        if (pos.y() < row.y)
            dist = row.y - pos.y();
        else if (pos.y() > row.y + row.height)
            dist = pos.y() - (row.y + row.height);
        if (dist < bestRowDist) {
            bestRowDist = dist;
            bestRow = ri;
        }
    }

    int bestMeasure = -1;
    qreal bestDistX = 1e12;
    for (const MeasureLayout &ml : m_measures) {
        if (bestRow >= 0 && ml.rowIndex != bestRow)
            continue;
        qreal dx = 0.0;
        if (pos.x() < ml.rect.left())
            dx = ml.rect.left() - pos.x();
        else if (pos.x() > ml.rect.right())
            dx = pos.x() - ml.rect.right();
        if (dx < bestDistX) {
            bestDistX = dx;
            bestMeasure = ml.measureIndex;
        }
    }
    return bestMeasure;
}

void TabCanvas::mousePressEvent(QMouseEvent *event) {
    if (event->button() != Qt::LeftButton || !m_backend) {
        event->ignore();
        return;
    }
    const HitResult hit = hitTest(event->position());
    if (hit.measureIndex < 0) {
        event->ignore();
        return;
    }
    if (event->modifiers() & Qt::ShiftModifier) {
        int anchor = m_loopAnchorMeasure >= 0
            ? m_loopAnchorMeasure
            : (m_backend->loopStartMeasure() >= 0
                ? m_backend->loopStartMeasure()
                : (m_backend->editMode() ? m_backend->cursorMeasure() : m_backend->playheadMeasure()));
        anchor = std::clamp(anchor, 0, static_cast<int>(m_measures.size()) - 1);
        m_loopAnchorMeasure = anchor;
        m_backend->setLoopRange(anchor, hit.measureIndex);
        update();
        event->accept();
        return;
    }
    setKeepMouseGrab(true);
    m_mousePressed = true;
    m_draggingLoop = false;
    m_pressPos = event->position();
    m_pressMeasure = hit.measureIndex;
    m_pressBeat = hit.beatIndex;
    m_pressString = hit.stringIndex;
    m_dragHoverMeasure = hit.measureIndex;
    event->accept();
}

void TabCanvas::mouseMoveEvent(QMouseEvent *event) {
    if (!m_mousePressed) {
        event->ignore();
        return;
    }
    const QPointF delta = event->position() - m_pressPos;
    const HitResult hit = hitTest(event->position());
    int targetMeasure = hit.measureIndex;
    if (!m_draggingLoop) {
        if (std::hypot(delta.x(), delta.y()) >= kDragThreshold
            || (targetMeasure >= 0 && targetMeasure != m_pressMeasure)) {
            m_draggingLoop = true;
        }
    }
    if (m_draggingLoop) {
        if (targetMeasure < 0)
            targetMeasure = nearestMeasureAt(event->position());
        if (targetMeasure >= 0 && targetMeasure != m_dragHoverMeasure)
            m_dragHoverMeasure = targetMeasure;
        update();
    }
    event->accept();
}

void TabCanvas::mouseReleaseEvent(QMouseEvent *event) {
    if (!m_mousePressed || !m_backend) {
        event->ignore();
        return;
    }
    setKeepMouseGrab(false);
    const bool wasDragging = m_draggingLoop;
    const int startM = m_pressMeasure;
    const int endM = m_dragHoverMeasure >= 0 ? m_dragHoverMeasure : m_pressMeasure;
    const int beat = m_pressBeat;
    const int stringIdx = m_pressString;

    m_mousePressed = false;
    m_draggingLoop = false;
    m_pressMeasure = -1;
    m_dragHoverMeasure = -1;

    if (wasDragging && startM >= 0) {
        m_backend->setLoopRange(startM, endM);
        m_loopAnchorMeasure = std::min(startM, endM);
    } else if (startM >= 0) {
        m_loopAnchorMeasure = startM;
        if (m_backend->editMode())
            m_backend->handleEditCanvasClick(startM, beat, stringIdx);
        else
            m_backend->seekTo(startM, beat);
    }
    update();
    event->accept();
}

void TabCanvas::mouseUngrabEvent() {
    m_mousePressed = false;
    m_draggingLoop = false;
    m_pressMeasure = -1;
    m_dragHoverMeasure = -1;
    setKeepMouseGrab(false);
    update();
}

void TabCanvas::paint(QPainter *painter) {
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    const Track *track = activeTrack();
    if (!track || m_rows.isEmpty()) {
        QFont f = painter->font();
        f.setPixelSize(14);
        painter->setFont(f);
        painter->setPen(m_mutedColor);
        painter->drawText(QRectF(0, 40, width(), 80), Qt::AlignCenter, QStringLiteral("No measures in this track."));
        return;
    }

    const qreal visTop = m_viewportY - 180.0;
    const qreal visBottom = m_viewportY + std::max<qreal>(m_viewportHeight, 400.0) + 180.0;

    for (const RowLayout &row : m_rows) {
        if (row.y + row.height < visTop || row.y > visBottom)
            continue;
        drawRow(painter, *track, row);
    }
}

void TabCanvas::drawRow(QPainter *painter, const Track &track, const RowLayout &row) {
    const int numStrings = stringCount(track);
    if (row.lastMeasure < row.firstMeasure)
        return;

    const qreal rowLeft = kPagePaddingX;
    const qreal rowRight = m_measures[row.lastMeasure].rect.right();

    int loopStart = -1;
    int loopEnd = -1;
    bool loopStrong = false;
    if (m_draggingLoop && m_pressMeasure >= 0) {
        loopStart = std::min(m_pressMeasure, m_dragHoverMeasure >= 0 ? m_dragHoverMeasure : m_pressMeasure);
        loopEnd = std::max(m_pressMeasure, m_dragHoverMeasure >= 0 ? m_dragHoverMeasure : m_pressMeasure);
        loopStrong = true;
    } else if (m_backend && m_backend->loopStartMeasure() >= 0 && m_backend->loopEndMeasure() >= 0) {
        loopStart = m_backend->loopStartMeasure();
        loopEnd = m_backend->loopEndMeasure();
        loopStrong = m_backend->loopEnabled();
    }

    if (loopStart >= 0) {
        for (int mi = row.firstMeasure; mi <= row.lastMeasure; ++mi) {
            if (mi < loopStart || mi > loopEnd)
                continue;
            const QRectF &mr = m_measures[mi].rect;
            QColor fill = m_accentColor;
            fill.setAlphaF(loopStrong ? (m_lightTheme ? 0.14 : 0.16) : 0.06);
            painter->fillRect(QRectF(mr.left(), row.staffTop - 10.0, mr.width(), (row.staffBottom - row.staffTop) + 20.0), fill);

            QColor barColor = m_accentColor;
            barColor.setAlphaF(loopStrong ? 0.85 : 0.35);
            painter->fillRect(QRectF(mr.left(), row.staffTop - 10.0, mr.width(), 2.0), barColor);
        }
    }

    QColor stringColor = m_foregroundColor;
    stringColor.setAlphaF(m_lightTheme ? 0.24 : 0.26);
    painter->setPen(QPen(stringColor, 1.0));
    for (int s = 0; s < numStrings; ++s) {
        const qreal sy = row.staffTop + s * kStringSpacing;
        painter->drawLine(QPointF(rowLeft + kClefWidth, sy), QPointF(rowRight, sy));
    }

    drawClef(painter, track, row, numStrings);

    QColor barPenColor = m_foregroundColor;
    barPenColor.setAlphaF(m_lightTheme ? 0.42 : 0.45);
    painter->setPen(QPen(barPenColor, 1.25));
    painter->drawLine(QPointF(rowLeft + kClefWidth, row.staffTop), QPointF(rowLeft + kClefWidth, row.staffBottom));

    for (int mi = row.firstMeasure; mi <= row.lastMeasure; ++mi)
        drawMeasure(painter, track, m_measures[mi], row, numStrings);
}

void TabCanvas::drawClef(QPainter *painter, const Track &track, const RowLayout &row, int numStrings) {
    QFont clefFont = painter->font();
    clefFont.setFamily(QStringLiteral("monospace"));
    clefFont.setPixelSize(10);
    clefFont.setBold(true);
    painter->setFont(clefFont);

    QColor clefColor = m_mutedColor;
    clefColor.setAlphaF(0.85);
    painter->setPen(clefColor);

    const int transpose = m_backend ? m_backend->transposeSemitones() : 0;
    const QVector<int> effectiveTuning = track.isDrums ? QVector<int>{} : transposedTuning(track.tuning, transpose);

    for (int s = 0; s < numStrings; ++s) {
        const qreal sy = row.staffTop + s * kStringSpacing;
        QString label;
        if (track.isDrums) {
            label = QString::fromLatin1(kDrumLaneLabels[static_cast<size_t>(std::clamp(s, 0, 5))]);
        } else if (s < effectiveTuning.size()) {
            label = pitchClassLabel(effectiveTuning[s]);
        } else {
            label = QString::number(s + 1);
        }
        painter->drawText(QRectF(kPagePaddingX, sy - 8.0, kClefWidth - 6.0, 16.0),
                          Qt::AlignRight | Qt::AlignVCenter,
                          label);
    }
}

void TabCanvas::drawMeasure(QPainter *painter, const Track &track, const MeasureLayout &ml, const RowLayout &row, int numStrings) {
    const Measure &measure = track.measures[ml.measureIndex];
    const bool isLastMeasure = (ml.measureIndex == static_cast<int>(track.measures.size()) - 1);

    QColor barPenColor = m_foregroundColor;
    barPenColor.setAlphaF(m_lightTheme ? 0.42 : 0.45);
    painter->setPen(QPen(barPenColor, 1.25));
    painter->drawLine(QPointF(ml.rect.right(), row.staffTop), QPointF(ml.rect.right(), row.staffBottom));
    if (isLastMeasure && measure.repeatClose == 0) {
        painter->setPen(QPen(barPenColor, 2.5));
        painter->drawLine(QPointF(ml.rect.right() - 4.0, row.staffTop), QPointF(ml.rect.right() - 4.0, row.staffBottom));
    }

    const qreal staffMid = (row.staffTop + row.staffBottom) * 0.5;
    if (measure.repeatOpen) {
        const qreal rx = ml.rect.left();
        painter->setPen(QPen(m_foregroundColor, 2.6));
        painter->drawLine(QPointF(rx + 1.5, row.staffTop), QPointF(rx + 1.5, row.staffBottom));
        painter->setPen(QPen(barPenColor, 1.1));
        painter->drawLine(QPointF(rx + 5.5, row.staffTop), QPointF(rx + 5.5, row.staffBottom));
        painter->setPen(Qt::NoPen);
        painter->setBrush(m_foregroundColor);
        painter->drawEllipse(QPointF(rx + 9.5, staffMid - kStringSpacing * 0.6), 2.1, 2.1);
        painter->drawEllipse(QPointF(rx + 9.5, staffMid + kStringSpacing * 0.6), 2.1, 2.1);
        painter->setBrush(Qt::NoBrush);
    }

    if (measure.repeatClose > 0) {
        const qreal rx = ml.rect.right();
        painter->setPen(QPen(m_foregroundColor, 2.6));
        painter->drawLine(QPointF(rx - 1.5, row.staffTop), QPointF(rx - 1.5, row.staffBottom));
        painter->setPen(QPen(barPenColor, 1.1));
        painter->drawLine(QPointF(rx - 5.5, row.staffTop), QPointF(rx - 5.5, row.staffBottom));
        painter->setPen(Qt::NoPen);
        painter->setBrush(m_foregroundColor);
        painter->drawEllipse(QPointF(rx - 9.5, staffMid - kStringSpacing * 0.6), 2.1, 2.1);
        painter->drawEllipse(QPointF(rx - 9.5, staffMid + kStringSpacing * 0.6), 2.1, 2.1);
        painter->setBrush(Qt::NoBrush);

        if (measure.repeatClose >= 2) {
            QFont repFont = painter->font();
            repFont.setPixelSize(10);
            repFont.setBold(true);
            repFont.setItalic(false);
            painter->setFont(repFont);
            painter->setPen(m_mutedColor);
            painter->drawText(QRectF(rx - 28.0, row.staffTop - 39.0, 26.0, 14.0),
                              Qt::AlignRight | Qt::AlignVCenter,
                              QStringLiteral("%1x").arg(measure.repeatClose));
        }
    }

    QFont headerFont = painter->font();
    headerFont.setPixelSize(11);
    headerFont.setBold(false);
    headerFont.setItalic(false);
    painter->setFont(headerFont);
    painter->setPen(m_mutedColor);
    painter->drawText(QRectF(ml.rect.left() + 4.0, row.staffTop - 39.0, 36.0, 14.0),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      QString::number(ml.measureIndex + 1));

    qreal headerCursorX = ml.rect.left() + 34.0;
    if (ml.showTempo && measure.tempo > 0) {
        QFont tempoFont = painter->font();
        tempoFont.setPixelSize(11);
        tempoFont.setBold(true);
        tempoFont.setItalic(false);
        painter->setFont(tempoFont);
        painter->setPen(m_foregroundColor);
        const QString tempoText = QStringLiteral("♩=%1").arg(measure.tempo);
        const QFontMetricsF fm(tempoFont);
        const qreal tw = fm.horizontalAdvance(tempoText) + 6.0;
        painter->drawText(QRectF(headerCursorX, row.staffTop - 40.0, tw, 15.0),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          tempoText);
        headerCursorX += tw + 6.0;
    }

    if (!measure.marker.trimmed().isEmpty()) {
        QFont markerFont = painter->font();
        markerFont.setPixelSize(11);
        markerFont.setBold(true);
        painter->setFont(markerFont);
        const QFontMetricsF fm(markerFont);
        const QString marker = measure.marker.trimmed();
        const qreal mw = std::min(ml.rect.right() - headerCursorX - 4.0, fm.horizontalAdvance(marker) + 12.0);
        if (mw > 18.0) {
            QColor pillBg = m_accentColor;
            pillBg.setAlphaF(m_lightTheme ? 0.16 : 0.22);
            const QRectF pillRect(ml.rect.left() + 4.0, row.y + 2.0, std::min(ml.rect.width() - 8.0, fm.horizontalAdvance(marker) + 12.0), 17.0);
            painter->setPen(Qt::NoPen);
            painter->setBrush(pillBg);
            painter->drawRoundedRect(pillRect, 4.0, 4.0);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(m_accentColor);
            painter->drawText(pillRect.adjusted(6.0, 0.0, -6.0, 0.0),
                              Qt::AlignLeft | Qt::AlignVCenter,
                              fm.elidedText(marker, Qt::ElideRight, pillRect.width() - 12.0));
        }
    }

    if (ml.showTimeSig) {
        QFont tsFont = painter->font();
        tsFont.setPixelSize(15);
        tsFont.setBold(true);
        tsFont.setItalic(false);
        painter->setFont(tsFont);
        painter->setPen(m_foregroundColor);
        const qreal tsX = ml.rect.left() + 6.0 + (measure.repeatOpen ? 10.0 : 0.0);
        painter->drawText(QRectF(tsX, staffMid - 18.0, kTimeSigWidth, 18.0),
                          Qt::AlignCenter,
                          QString::number(measure.timeSigNum));
        painter->drawText(QRectF(tsX, staffMid, kTimeSigWidth, 18.0),
                          Qt::AlignCenter,
                          QString::number(measure.timeSigDen));
    }

    const int playheadM = m_backend ? m_backend->playheadMeasure() : -1;
    const int playheadB = m_backend ? m_backend->playheadBeat() : -1;
    const bool isEditMode = m_backend && m_backend->editMode();
    const int cursorM = isEditMode ? m_backend->cursorMeasure() : -1;
    const int cursorB = isEditMode ? m_backend->cursorBeat() : -1;
    const int cursorS = isEditMode ? std::clamp(m_backend->cursorString(), 0, numStrings - 1) : -1;

    if (playheadM == ml.measureIndex && playheadB >= 0 && playheadB < ml.beats.size()) {
        const qreal px = ml.beats[playheadB].x;
        QColor bandColor = m_accentColor;
        bandColor.setAlphaF(isEditMode ? 0.08 : (m_lightTheme ? 0.20 : 0.24));
        painter->fillRect(QRectF(px - 11.0, row.staffTop - 6.0, 22.0, (row.staffBottom - row.staffTop) + 12.0), bandColor);
        painter->setPen(QPen(m_accentColor, isEditMode ? 1.25 : 2.0));
        painter->drawLine(QPointF(px, row.staffTop - 6.0), QPointF(px, row.staffBottom + 6.0));
    }

    if (isEditMode && cursorM == ml.measureIndex && cursorB >= 0 && cursorB < ml.beats.size()) {
        const qreal cx = ml.beats[cursorB].x;
        const qreal cy = row.staffTop + cursorS * kStringSpacing;
        QColor colFill = m_accentColor;
        colFill.setAlphaF(m_lightTheme ? 0.10 : 0.12);
        painter->fillRect(QRectF(cx - 12.0, row.staffTop - 6.0, 24.0, (row.staffBottom - row.staffTop) + 12.0), colFill);

        const QRectF cellRect(cx - 12.0, cy - 9.0, 24.0, 18.0);
        QColor cellFill = m_accentColor;
        cellFill.setAlphaF(m_lightTheme ? 0.24 : 0.28);
        painter->setBrush(cellFill);
        painter->setPen(QPen(m_accentColor, 2.0));
        painter->drawRoundedRect(cellRect, 4.0, 4.0);
        painter->setBrush(Qt::NoBrush);
    }

    const bool prevMeasureEndsPm = (ml.measureIndex > 0)
        && !track.measures[ml.measureIndex - 1].beats.isEmpty()
        && track.measures[ml.measureIndex - 1].beats.last().palmMute;
    const bool nextMeasureStartsPm = (ml.measureIndex + 1 < track.measures.size())
        && !track.measures[ml.measureIndex + 1].beats.isEmpty()
        && track.measures[ml.measureIndex + 1].beats.first().palmMute;

    const auto drawSpanner = [&](bool useLetRing, qreal spannerY, const QString &label, bool prevCont, bool nextCont) {
        int bi = 0;
        while (bi < measure.beats.size() && bi < ml.beats.size()) {
            const Beat &curBeat = measure.beats[bi];
            const bool active = (useLetRing ? curBeat.letRing : curBeat.palmMute) && curBeat.text.isEmpty();
            if (!active) {
                ++bi;
                continue;
            }
            int endBi = bi;
            while (endBi + 1 < measure.beats.size() && endBi + 1 < ml.beats.size()
                   && (useLetRing ? measure.beats[endBi + 1].letRing : measure.beats[endBi + 1].palmMute)
                   && measure.beats[endBi + 1].text.isEmpty()) {
                ++endBi;
            }
            const bool continuesFromPrev = (bi == 0 && prevCont);
            const bool continuesToNext = (endBi == static_cast<int>(measure.beats.size()) - 1 && nextCont);
            const qreal x1 = continuesFromPrev ? ml.rect.left() : (ml.beats[bi].x - 6.0);
            const qreal x2 = continuesToNext ? ml.rect.right() : (ml.beats[endBi].x + 8.0);

            qreal dashStart = x1;
            if (!continuesFromPrev) {
                QFont spFont = painter->font();
                spFont.setPixelSize(9);
                spFont.setBold(true);
                spFont.setItalic(useLetRing);
                const QFontMetricsF spFm(spFont);
                const qreal labelWidth = spFm.horizontalAdvance(label) + 4.0;
                painter->setFont(spFont);
                painter->setPen(m_mutedColor);
                painter->drawText(QRectF(x1, spannerY - 7.0, labelWidth, 12.0),
                                  Qt::AlignLeft | Qt::AlignVCenter,
                                  label);
                dashStart = x1 + labelWidth;
            }

            if (x2 > dashStart + 3.0) {
                QPen dashPen(m_mutedColor, 1.0, Qt::DashLine);
                painter->setPen(dashPen);
                painter->drawLine(QPointF(dashStart, spannerY - 1.0), QPointF(x2, spannerY - 1.0));
                if (!continuesToNext)
                    painter->drawLine(QPointF(x2, spannerY - 1.0), QPointF(x2, spannerY + 3.0));
            }
            bi = endBi + 1;
        }
    };

    const bool prevMeasureEndsLr = (ml.measureIndex > 0)
        && !track.measures[ml.measureIndex - 1].beats.isEmpty()
        && track.measures[ml.measureIndex - 1].beats.last().letRing;
    const bool nextMeasureStartsLr = (ml.measureIndex + 1 < track.measures.size())
        && !track.measures[ml.measureIndex + 1].beats.isEmpty()
        && track.measures[ml.measureIndex + 1].beats.first().letRing;

    drawSpanner(false, row.staffTop - 22.0, QStringLiteral("P.M."), prevMeasureEndsPm, nextMeasureStartsPm);
    drawSpanner(true, row.staffTop - 22.0, QStringLiteral("let ring"), prevMeasureEndsLr, nextMeasureStartsLr);

    for (int i = 0; i < measure.beats.size() && i < ml.beats.size(); ++i) {
        const QString &txt = measure.beats[i].text;
        if (txt.isEmpty())
            continue;
        QFont txtFont = painter->font();
        txtFont.setPixelSize(9);
        txtFont.setBold(true);
        txtFont.setItalic(false);
        const QFontMetricsF txtFm(txtFont);
        const qreal tx = ml.beats[i].x - 6.0;
        const qreal maxW = std::max<qreal>(24.0, ml.rect.right() - tx - 2.0);
        const qreal tw = std::min(maxW, txtFm.horizontalAdvance(txt) + 4.0);
        painter->setFont(txtFont);
        painter->setPen(m_mutedColor);
        painter->drawText(QRectF(tx, row.staffTop - 29.0, tw, 12.0),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          txtFm.elidedText(txt, Qt::ElideRight, tw));
    }

    QFont fretFont = painter->font();
    fretFont.setPixelSize(12);
    fretFont.setBold(true);
    fretFont.setItalic(false);
    const QFontMetricsF fretFm(fretFont);

    QFont graceFont = painter->font();
    graceFont.setPixelSize(9);
    graceFont.setBold(true);
    graceFont.setItalic(false);

    QFont techFont = painter->font();
    techFont.setPixelSize(9);
    techFont.setBold(true);
    techFont.setItalic(false);

    for (int i = 0; i < measure.beats.size() && i < ml.beats.size(); ++i) {
        const Beat &beat = measure.beats[i];
        const qreal bx = ml.beats[i].x;
        const qreal bw = ml.beats[i].width;
        const bool isActiveBeat = (playheadM == ml.measureIndex && playheadB == i);

        if (beat.rest || beat.notes.isEmpty()) {
            drawRest(painter, beat.duration, bx, (row.staffTop + row.staffBottom) * 0.5);
            continue;
        }

        bool beatHasVibrato = false;
        bool beatHasTrill = false;
        QString beatHarmonic;
        int minStr = numStrings - 1;
        int maxStr = 0;

        for (const Note &note : beat.notes) {
            const int s = std::clamp(note.string, 0, numStrings - 1);
            minStr = std::min(minStr, s);
            maxStr = std::max(maxStr, s);
            if (note.vibrato)
                beatHasVibrato = true;
            if (note.trill)
                beatHasTrill = true;
            if (!note.harmonic.isEmpty() && beatHarmonic.isEmpty())
                beatHarmonic = note.harmonic;

            const qreal sy = row.staffTop + s * kStringSpacing;

            QString text;
            if (track.isDrums) {
                text = drumSymbolForNote(note);
            } else if (note.dead) {
                text = QStringLiteral("X");
            } else if (note.harmonic == QLatin1String("N.H.")) {
                text = QStringLiteral("<%1>").arg(note.fret);
            } else if (note.ghost) {
                text = QStringLiteral("(%1)").arg(note.fret);
            } else {
                text = QString::number(note.fret);
            }

            const QFont &useFont = note.grace ? graceFont : fretFont;
            const QFontMetricsF useFm(useFont);
            const qreal tw = std::max<qreal>(note.grace ? 10.0 : 12.0, useFm.horizontalAdvance(text) + 5.0);
            const qreal drawX = note.grace ? (bx - 4.0) : bx;
            const QRectF haloRect(drawX - tw * 0.5, sy - 7.5, tw, 15.0);
            painter->fillRect(haloRect, m_backgroundColor);

            painter->setFont(useFont);
            painter->setPen(isActiveBeat ? m_accentColor : m_foregroundColor);
            painter->drawText(haloRect, Qt::AlignCenter, text);

            const bool hasNextBeat = (i + 1 < measure.beats.size() && i + 1 < ml.beats.size());
            const Note *nextSameString = nullptr;
            qreal nextX = bx + 18.0;
            if (hasNextBeat) {
                nextSameString = findNoteOnString(measure.beats[i + 1], s);
                nextX = ml.beats[i + 1].x;
            } else if (ml.measureIndex + 1 < track.measures.size() && !track.measures[ml.measureIndex + 1].beats.isEmpty()) {
                nextSameString = findNoteOnString(track.measures[ml.measureIndex + 1].beats.first(), s);
                nextX = ml.rect.right() - 2.0;
            }

            if (note.hammerOn && nextSameString) {
                const qreal midX = (bx + nextX) * 0.5;
                QPainterPath arc;
                arc.moveTo(bx + 3.0, sy - 7.0);
                arc.quadTo(midX, sy - 16.0, nextX - 3.0, sy - 7.0);
                painter->setPen(QPen(m_mutedColor, 1.1));
                painter->drawPath(arc);

                painter->setFont(techFont);
                const QString hp = nextSameString->fret > note.fret
                    ? QStringLiteral("H")
                    : (nextSameString->fret < note.fret ? QStringLiteral("P") : QStringLiteral("H"));
                painter->drawText(QRectF(midX - 6.0, sy - 23.0, 12.0, 10.0), Qt::AlignCenter, hp);
            }

            const int st = note.slideType != 0 ? note.slideType : (note.slide ? 1 : 0);
            if (st != 0) {
                painter->setPen(QPen(m_mutedColor, 1.25));
                if (st == 3) {
                    const qreal xEnd = drawX - tw * 0.5 - 1.0;
                    painter->drawLine(QPointF(xEnd - 8.0, sy + 4.5), QPointF(xEnd, sy - 3.5));
                } else if (st == 4) {
                    const qreal xEnd = drawX - tw * 0.5 - 1.0;
                    painter->drawLine(QPointF(xEnd - 8.0, sy - 4.5), QPointF(xEnd, sy + 3.5));
                } else if (st == 5) {
                    const qreal xStart = drawX + tw * 0.5 + 1.0;
                    painter->drawLine(QPointF(xStart, sy - 3.5), QPointF(xStart + 8.0, sy + 4.5));
                } else if (st == 6) {
                    const qreal xStart = drawX + tw * 0.5 + 1.0;
                    painter->drawLine(QPointF(xStart, sy + 4.5), QPointF(xStart + 8.0, sy - 3.5));
                } else {
                    const qreal xStart = drawX + tw * 0.5 + 1.0;
                    const qreal xEnd = nextSameString ? (nextX - 7.0) : (xStart + 9.0);
                    const bool descending = nextSameString && nextSameString->fret < note.fret;
                    if (descending)
                        painter->drawLine(QPointF(xStart, sy - 4.0), QPointF(xEnd, sy + 4.0));
                    else
                        painter->drawLine(QPointF(xStart, sy + 4.0), QPointF(xEnd, sy - 4.0));
                    if (st == 2 && nextSameString) {
                        const qreal midX = (bx + nextX) * 0.5;
                        QPainterPath slur;
                        slur.moveTo(bx + 3.0, sy - 7.0);
                        slur.quadTo(midX, sy - 15.0, nextX - 3.0, sy - 7.0);
                        painter->setPen(QPen(m_mutedColor, 1.0));
                        painter->drawPath(slur);
                    }
                }
            }

            if (note.bend) {
                const qreal bendX = drawX + tw * 0.5 + 2.0;
                const qreal bendTopY = sy - 11.0;
                QPainterPath bendPath;
                bendPath.moveTo(bendX, sy + 2.0);
                bendPath.quadTo(bendX + 6.0, sy + 1.0, bendX + 6.0, bendTopY);
                painter->setPen(QPen(m_accentColor, 1.15));
                painter->drawPath(bendPath);
                painter->drawLine(QPointF(bendX + 3.5, bendTopY + 3.0), QPointF(bendX + 6.0, bendTopY));
                painter->drawLine(QPointF(bendX + 8.5, bendTopY + 3.0), QPointF(bendX + 6.0, bendTopY));

                painter->setFont(techFont);
                painter->drawText(QRectF(bendX - 4.0, bendTopY - 10.0, 24.0, 10.0),
                                  Qt::AlignCenter,
                                  bendLabelForValue(note.bendValue));
            }

            if (note.tie) {
                if (i > 0) {
                    const qreal prevX = ml.beats[i - 1].x;
                    const qreal midX = (prevX + bx) * 0.5;
                    QPainterPath tieArc;
                    tieArc.moveTo(prevX + 4.0, sy + 6.0);
                    tieArc.quadTo(midX, sy + 13.0, bx - 4.0, sy + 6.0);
                    painter->setPen(QPen(m_mutedColor, 1.1));
                    painter->drawPath(tieArc);
                } else if (ml.measureIndex > 0) {
                    const qreal startX = ml.rect.left() + 2.0;
                    const qreal midX = (startX + bx) * 0.5;
                    QPainterPath tieArc;
                    tieArc.moveTo(startX, sy + 6.0);
                    tieArc.quadTo(midX, sy + 12.0, bx - 4.0, sy + 6.0);
                    painter->setPen(QPen(m_mutedColor, 1.1));
                    painter->drawPath(tieArc);
                }
            }
        }

        if (beat.brush != 0 && beat.notes.size() >= 2 && minStr < maxStr) {
            const qreal ax = bx - 10.0;
            const qreal yTop = row.staffTop + minStr * kStringSpacing - 3.0;
            const qreal yBot = row.staffTop + maxStr * kStringSpacing + 3.0;
            painter->setPen(QPen(m_mutedColor, 1.1));
            painter->drawLine(QPointF(ax, yTop), QPointF(ax, yBot));
            if (beat.brush == 1) {
                painter->drawLine(QPointF(ax - 2.5, yBot - 3.5), QPointF(ax, yBot));
                painter->drawLine(QPointF(ax + 2.5, yBot - 3.5), QPointF(ax, yBot));
            } else {
                painter->drawLine(QPointF(ax - 2.5, yTop + 3.5), QPointF(ax, yTop));
                painter->drawLine(QPointF(ax + 2.5, yTop + 3.5), QPointF(ax, yTop));
            }
        }

        const qreal topMarkY = row.staffTop - 12.0;
        if (beatHasVibrato) {
            drawVibratoWave(painter, bx - 7.0, bx + std::min<qreal>(bw * 0.55, 22.0), topMarkY, m_accentColor);
        } else if (beatHasTrill) {
            painter->setFont(techFont);
            painter->setPen(m_accentColor);
            painter->drawText(QRectF(bx - 8.0, topMarkY - 6.0, 16.0, 11.0), Qt::AlignCenter, QStringLiteral("tr"));
        } else if (!beatHarmonic.isEmpty()) {
            painter->setFont(techFont);
            painter->setPen(m_mutedColor);
            painter->drawText(QRectF(bx - 12.0, topMarkY - 6.0, 24.0, 11.0), Qt::AlignCenter, beatHarmonic);
        } else if (beat.tap || beat.slap || beat.pop) {
            painter->setFont(techFont);
            painter->setPen(m_accentColor);
            const QString lbl = beat.tap
                ? QStringLiteral("T")
                : (beat.slap ? QStringLiteral("S") : QStringLiteral("P"));
            painter->drawText(QRectF(bx - 8.0, topMarkY - 6.0, 16.0, 11.0), Qt::AlignCenter, lbl);
        }
    }

    drawRhythm(painter, measure, ml, row);
}

void TabCanvas::drawRhythm(QPainter *painter, const Measure &measure, const MeasureLayout &ml, const RowLayout &row) {
    const qreal stemTop = row.staffBottom + 6.0;
    const qreal stemBottom = row.staffBottom + 23.0;
    const qreal halfStemTop = row.staffBottom + 13.0;

    QColor stemColor = m_foregroundColor;
    stemColor.setAlphaF(m_lightTheme ? 0.65 : 0.70);

    const int n = std::min(static_cast<int>(measure.beats.size()), static_cast<int>(ml.beats.size()));
    if (n <= 0)
        return;

    QVector<int> groupIds(n, -1);
    double accum = 0.0;
    int currentGroup = 0;
    int prevBeatFloor = -1;
    for (int i = 0; i < n; ++i) {
        const Beat &b = measure.beats[i];
        const bool beamable = !b.rest && !b.notes.isEmpty() && beamCountForDuration(b.duration) > 0;
        const int beatFloor = static_cast<int>(std::floor(accum + 1e-4));
        if (beamable) {
            if (i > 0 && groupIds[i - 1] >= 0 && beatFloor == prevBeatFloor) {
                groupIds[i] = groupIds[i - 1];
            } else {
                groupIds[i] = ++currentGroup;
            }
        }
        prevBeatFloor = beatFloor;
        accum += beatDurationUnits(b);
    }

    painter->setPen(QPen(stemColor, 1.2));
    for (int i = 0; i < n; ++i) {
        const Beat &b = measure.beats[i];
        if (b.rest || b.notes.isEmpty() || b.duration == 1)
            continue;
        const qreal x = ml.beats[i].x;
        const qreal top = (b.duration == 2) ? halfStemTop : stemTop;
        painter->drawLine(QPointF(x, top), QPointF(x, stemBottom));

        if (b.dotted) {
            painter->setBrush(stemColor);
            painter->drawEllipse(QPointF(x + 4.5, stemBottom - 2.0), 1.6, 1.6);
            painter->setBrush(Qt::NoBrush);
        }

        if (b.tremoloPicking) {
            painter->setPen(QPen(stemColor, 1.4));
            for (int t = 0; t < 3; ++t) {
                const qreal ty = top + 4.0 + t * 3.5;
                painter->drawLine(QPointF(x - 4.0, ty + 2.0), QPointF(x + 4.0, ty - 2.0));
            }
            painter->setPen(QPen(stemColor, 1.2));
        }

        bool hasStaccato = false;
        int maxAccent = 0;
        for (const Note &note : b.notes) {
            if (note.staccato)
                hasStaccato = true;
            maxAccent = std::max(maxAccent, note.accent);
        }

        qreal markY = stemBottom + 7.0;
        if (hasStaccato) {
            painter->setBrush(m_foregroundColor);
            painter->setPen(Qt::NoPen);
            painter->drawEllipse(QPointF(x, markY - 1.5), 1.6, 1.6);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(stemColor, 1.2));
            markY += 7.0;
        }

        if (maxAccent > 0) {
            QFont accFont = painter->font();
            accFont.setPixelSize(11);
            accFont.setBold(true);
            painter->setFont(accFont);
            painter->setPen(m_foregroundColor);
            painter->drawText(QRectF(x - 6.0, markY - 5.0, 12.0, 11.0),
                              Qt::AlignCenter,
                              maxAccent == 2 ? QStringLiteral("^") : QStringLiteral(">"));
            painter->setPen(QPen(stemColor, 1.2));
            markY += 8.0;
        }

        if (b.pickStroke != 0) {
            QFont pickFont = painter->font();
            pickFont.setPixelSize(10);
            pickFont.setBold(true);
            painter->setFont(pickFont);
            painter->setPen(m_mutedColor);
            painter->drawText(QRectF(x - 6.0, markY - 5.0, 12.0, 11.0),
                              Qt::AlignCenter,
                              b.pickStroke == 1 ? QStringLiteral("⊓") : QStringLiteral("∨"));
            painter->setPen(QPen(stemColor, 1.2));
        }
    }

    int i = 0;
    while (i < n) {
        if (groupIds[i] < 0) {
            ++i;
            continue;
        }
        int j = i;
        while (j + 1 < n && groupIds[j + 1] == groupIds[i])
            ++j;

        if (j == i) {
            const int beams = beamCountForDuration(measure.beats[i].duration);
            const qreal x = ml.beats[i].x;
            painter->setPen(QPen(stemColor, 1.6));
            for (int k = 0; k < beams; ++k) {
                const qreal fy = stemBottom - k * 3.5;
                painter->drawLine(QPointF(x, fy), QPointF(x + 6.5, fy - 3.0));
            }
        } else {
            const qreal x1 = ml.beats[i].x;
            const qreal x2 = ml.beats[j].x;
            painter->setPen(QPen(stemColor, 2.2));
            painter->drawLine(QPointF(x1, stemBottom), QPointF(x2, stemBottom));

            for (int level = 2; level <= 3; ++level) {
                const qreal by = stemBottom - (level - 1) * 3.6;
                int k = i;
                while (k <= j) {
                    if (beamCountForDuration(measure.beats[k].duration) < level) {
                        ++k;
                        continue;
                    }
                    int endK = k;
                    while (endK + 1 <= j && beamCountForDuration(measure.beats[endK + 1].duration) >= level)
                        ++endK;
                    if (endK > k) {
                        painter->drawLine(QPointF(ml.beats[k].x, by), QPointF(ml.beats[endK].x, by));
                    } else {
                        const qreal stubDir = (k == j) ? -6.0 : 6.0;
                        painter->drawLine(QPointF(ml.beats[k].x, by), QPointF(ml.beats[k].x + stubDir, by));
                    }
                    k = endK + 1;
                }
            }
        }
        i = j + 1;
    }

    QFont tripFont = painter->font();
    tripFont.setPixelSize(9);
    tripFont.setBold(true);
    painter->setFont(tripFont);
    painter->setPen(m_mutedColor);
    int ti = 0;
    while (ti < n) {
        if (measure.beats[ti].tuplet != 3) {
            ++ti;
            continue;
        }
        int tj = ti;
        while (tj + 1 < n && measure.beats[tj + 1].tuplet == 3 && (tj - ti) < 2)
            ++tj;
        if (tj > ti) {
            const qreal tx1 = ml.beats[ti].x - 3.0;
            const qreal tx2 = ml.beats[tj].x + 3.0;
            const qreal ty = stemBottom + 6.0;
            painter->drawLine(QPointF(tx1, ty - 2.0), QPointF(tx1, ty));
            painter->drawLine(QPointF(tx2, ty - 2.0), QPointF(tx2, ty));
            painter->drawText(QRectF(tx1, ty - 5.0, tx2 - tx1, 10.0), Qt::AlignCenter, QStringLiteral("3"));
        }
        ti = tj + 1;
    }
}

void TabCanvas::drawRest(QPainter *painter, int duration, qreal x, qreal staffCenterY) {
    QColor restColor = m_mutedColor;
    restColor.setAlphaF(0.75);
    painter->setPen(QPen(restColor, 1.4));
    painter->setBrush(restColor);

    if (duration == 1) {
        painter->drawRect(QRectF(x - 5.0, staffCenterY - 4.0, 10.0, 4.0));
    } else if (duration == 2) {
        painter->drawRect(QRectF(x - 5.0, staffCenterY, 10.0, 4.0));
    } else if (duration == 4) {
        painter->setBrush(Qt::NoBrush);
        QPainterPath p;
        p.moveTo(x - 2.0, staffCenterY - 8.0);
        p.lineTo(x + 2.5, staffCenterY - 2.0);
        p.lineTo(x - 2.5, staffCenterY + 3.0);
        p.lineTo(x + 2.0, staffCenterY + 8.0);
        painter->drawPath(p);
    } else {
        painter->drawEllipse(QPointF(x - 2.0, staffCenterY - 2.0), 2.0, 2.0);
        painter->setBrush(Qt::NoBrush);
        painter->drawLine(QPointF(x - 0.5, staffCenterY - 1.5), QPointF(x + 3.0, staffCenterY - 3.0));
        painter->drawLine(QPointF(x + 3.0, staffCenterY - 3.0), QPointF(x - 1.0, staffCenterY + 7.0));
        if (duration >= 16) {
            painter->setBrush(restColor);
            painter->drawEllipse(QPointF(x - 3.0, staffCenterY + 3.0), 1.8, 1.8);
            painter->setBrush(Qt::NoBrush);
        }
    }
    painter->setBrush(Qt::NoBrush);
}
