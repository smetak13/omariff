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
constexpr qreal kHeaderHeight = 48.0;
constexpr qreal kRhythmHeight = 36.0;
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
            relayout();
            update();
        });
        connect(m_backend, &Backend::activeTrackIndexChanged, this, [this]() {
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
        qreal total = kMeasurePadLeft + kMeasurePadRight + beatsW + (showTimeSig ? kTimeSigWidth : 0.0);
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
            ml.contentLeft = cursorX + kMeasurePadLeft + (ml.showTimeSig ? kTimeSigWidth : 0.0);

            const Measure &m = track->measures[mi];
            const qreal contentW = std::max(24.0, (cursorX + w - kMeasurePadRight) - ml.contentLeft);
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

TabCanvas::HitResult TabCanvas::hitTest(const QPointF &pos) const {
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
            return HitResult{ml.measureIndex, bestBeat};
        }
    }
    return HitResult{-1, 0};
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
    m_mousePressed = true;
    m_draggingLoop = false;
    m_pressPos = event->position();
    m_pressMeasure = hit.measureIndex;
    m_pressBeat = hit.beatIndex;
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
    if (!m_draggingLoop) {
        if (std::hypot(delta.x(), delta.y()) >= kDragThreshold
            || (hit.measureIndex >= 0 && hit.measureIndex != m_pressMeasure)) {
            m_draggingLoop = true;
        }
    }
    if (m_draggingLoop && hit.measureIndex >= 0 && hit.measureIndex != m_dragHoverMeasure) {
        m_dragHoverMeasure = hit.measureIndex;
        update();
    } else if (m_draggingLoop) {
        update();
    }
    event->accept();
}

void TabCanvas::mouseReleaseEvent(QMouseEvent *event) {
    if (!m_mousePressed || !m_backend) {
        event->ignore();
        return;
    }
    const bool wasDragging = m_draggingLoop;
    const int startM = m_pressMeasure;
    const int endM = m_dragHoverMeasure >= 0 ? m_dragHoverMeasure : m_pressMeasure;
    const int beat = m_pressBeat;

    m_mousePressed = false;
    m_draggingLoop = false;
    m_pressMeasure = -1;
    m_dragHoverMeasure = -1;

    if (wasDragging && startM >= 0) {
        m_backend->setLoopRange(startM, endM);
    } else if (startM >= 0) {
        m_backend->seekTo(startM, beat);
    }
    update();
    event->accept();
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
    if (isLastMeasure) {
        painter->setPen(QPen(barPenColor, 2.5));
        painter->drawLine(QPointF(ml.rect.right() - 4.0, row.staffTop), QPointF(ml.rect.right() - 4.0, row.staffBottom));
    }

    QFont headerFont = painter->font();
    headerFont.setPixelSize(11);
    headerFont.setBold(false);
    painter->setFont(headerFont);
    painter->setPen(m_mutedColor);
    painter->drawText(QRectF(ml.rect.left() + 4.0, row.staffTop - 28.0, 36.0, 14.0),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      QString::number(ml.measureIndex + 1));

    qreal headerCursorX = ml.rect.left() + 34.0;
    if (ml.showTempo && measure.tempo > 0) {
        QFont tempoFont = painter->font();
        tempoFont.setPixelSize(11);
        tempoFont.setBold(true);
        painter->setFont(tempoFont);
        painter->setPen(m_foregroundColor);
        const QString tempoText = QStringLiteral("♩=%1").arg(measure.tempo);
        const QFontMetricsF fm(tempoFont);
        const qreal tw = fm.horizontalAdvance(tempoText) + 6.0;
        painter->drawText(QRectF(headerCursorX, row.staffTop - 29.0, tw, 15.0),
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
        painter->setFont(tsFont);
        painter->setPen(m_foregroundColor);
        const qreal staffMid = (row.staffTop + row.staffBottom) * 0.5;
        const qreal tsX = ml.rect.left() + 6.0;
        painter->drawText(QRectF(tsX, staffMid - 18.0, kTimeSigWidth, 18.0),
                          Qt::AlignCenter,
                          QString::number(measure.timeSigNum));
        painter->drawText(QRectF(tsX, staffMid, kTimeSigWidth, 18.0),
                          Qt::AlignCenter,
                          QString::number(measure.timeSigDen));
    }

    const int playheadM = m_backend ? m_backend->playheadMeasure() : -1;
    const int playheadB = m_backend ? m_backend->playheadBeat() : -1;

    if (playheadM == ml.measureIndex && playheadB >= 0 && playheadB < ml.beats.size()) {
        const qreal px = ml.beats[playheadB].x;
        QColor bandColor = m_accentColor;
        bandColor.setAlphaF(m_lightTheme ? 0.20 : 0.24);
        painter->fillRect(QRectF(px - 11.0, row.staffTop - 6.0, 22.0, (row.staffBottom - row.staffTop) + 12.0), bandColor);
        painter->setPen(QPen(m_accentColor, 2.0));
        painter->drawLine(QPointF(px, row.staffTop - 6.0), QPointF(px, row.staffBottom + 6.0));
    }

    int bi = 0;
    while (bi < measure.beats.size() && bi < ml.beats.size()) {
        if (!measure.beats[bi].palmMute) {
            ++bi;
            continue;
        }
        int endBi = bi;
        while (endBi + 1 < measure.beats.size() && endBi + 1 < ml.beats.size() && measure.beats[endBi + 1].palmMute)
            ++endBi;
        const qreal x1 = ml.beats[bi].x - 6.0;
        const qreal x2 = ml.beats[endBi].x + 8.0;
        const qreal pmY = row.staffTop - 10.0;

        QFont pmFont = painter->font();
        pmFont.setPixelSize(9);
        pmFont.setBold(true);
        painter->setFont(pmFont);
        painter->setPen(m_mutedColor);
        painter->drawText(QRectF(x1, pmY - 7.0, 20.0, 12.0), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("PM"));

        if (x2 > x1 + 20.0) {
            QPen dashPen(m_mutedColor, 1.0, Qt::DashLine);
            painter->setPen(dashPen);
            painter->drawLine(QPointF(x1 + 18.0, pmY - 1.0), QPointF(x2, pmY - 1.0));
            painter->drawLine(QPointF(x2, pmY - 1.0), QPointF(x2, pmY + 3.0));
        }
        bi = endBi + 1;
    }

    QFont fretFont = painter->font();
    fretFont.setPixelSize(12);
    fretFont.setBold(true);
    const QFontMetricsF fretFm(fretFont);

    QFont techFont = painter->font();
    techFont.setPixelSize(9);
    techFont.setBold(true);

    for (int i = 0; i < measure.beats.size() && i < ml.beats.size(); ++i) {
        const Beat &beat = measure.beats[i];
        const qreal bx = ml.beats[i].x;
        const bool isActiveBeat = (playheadM == ml.measureIndex && playheadB == i);

        if (beat.rest || beat.notes.isEmpty()) {
            drawRest(painter, beat.duration, bx, (row.staffTop + row.staffBottom) * 0.5);
            continue;
        }

        for (const Note &note : beat.notes) {
            const int s = std::clamp(note.string, 0, numStrings - 1);
            const qreal sy = row.staffTop + s * kStringSpacing;

            QString text;
            if (track.isDrums) {
                text = drumSymbolForNote(note);
            } else {
                text = note.ghost
                    ? QStringLiteral("(%1)").arg(note.fret)
                    : QString::number(note.fret);
            }

            const qreal tw = std::max<qreal>(12.0, fretFm.horizontalAdvance(text) + 5.0);
            const QRectF haloRect(bx - tw * 0.5, sy - 7.5, tw, 15.0);
            painter->fillRect(haloRect, m_backgroundColor);

            painter->setFont(fretFont);
            painter->setPen(isActiveBeat ? m_accentColor : m_foregroundColor);
            painter->drawText(haloRect, Qt::AlignCenter, text);

            const bool hasNextBeat = (i + 1 < measure.beats.size() && i + 1 < ml.beats.size());
            const Note *nextSameString = hasNextBeat ? findNoteOnString(measure.beats[i + 1], s) : nullptr;
            const qreal nextX = hasNextBeat ? ml.beats[i + 1].x : (bx + 18.0);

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

            if (note.slide) {
                const qreal xStart = bx + tw * 0.5 + 1.0;
                const qreal xEnd = nextSameString ? (nextX - 7.0) : (xStart + 9.0);
                const bool descending = nextSameString && nextSameString->fret < note.fret;
                painter->setPen(QPen(m_mutedColor, 1.2));
                if (descending)
                    painter->drawLine(QPointF(xStart, sy - 4.0), QPointF(xEnd, sy + 4.0));
                else
                    painter->drawLine(QPointF(xStart, sy + 4.0), QPointF(xEnd, sy - 4.0));
            }

            if (note.bend) {
                const qreal bendX = bx + tw * 0.5 + 2.0;
                QPainterPath bendPath;
                bendPath.moveTo(bendX, sy + 2.0);
                bendPath.quadTo(bendX + 5.0, sy + 1.0, bendX + 5.0, sy - 7.0);
                painter->setPen(QPen(m_accentColor, 1.1));
                painter->drawPath(bendPath);
                painter->drawLine(QPointF(bendX + 3.0, sy - 5.0), QPointF(bendX + 5.0, sy - 7.0));
                painter->drawLine(QPointF(bendX + 7.0, sy - 5.0), QPointF(bendX + 5.0, sy - 7.0));

                painter->setFont(techFont);
                painter->drawText(QRectF(bendX + 2.0, sy - 16.0, 10.0, 10.0), Qt::AlignCenter, QStringLiteral("b"));
            }

            if (note.vibrato) {
                painter->setFont(techFont);
                painter->setPen(m_mutedColor);
                painter->drawText(QRectF(bx - 6.0, sy - 16.0, 12.0, 10.0), Qt::AlignCenter, QStringLiteral("~"));
            }

            if (note.tie && i > 0) {
                const qreal prevX = ml.beats[i - 1].x;
                const qreal midX = (prevX + bx) * 0.5;
                QPainterPath tieArc;
                tieArc.moveTo(prevX + 4.0, sy + 6.0);
                tieArc.quadTo(midX, sy + 13.0, bx - 4.0, sy + 6.0);
                painter->setPen(QPen(m_mutedColor, 1.1));
                painter->drawPath(tieArc);
            }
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
