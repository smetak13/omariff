#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector>
#include <optional>

#include "tabmodel.h"

struct EditorCursor {
    int measure = 0;
    int beat = 0;
    int string = 0;

    bool operator==(const EditorCursor &) const = default;
};

class TabEditor : public QObject {
    Q_OBJECT

public:
    static constexpr int MaxUndoSteps = 120;
    static constexpr int MaxFret = 24;
    static constexpr int FretBufferTimeoutMs = 500;

    explicit TabEditor(QObject *parent = nullptr);

    void resetForDocument(const TabDocument &doc);
    void markSaved(const TabDocument &doc);
    void updateSavedFavorite(bool favorite);
    void updateSavedTrackMix(int trackIndex, double volume, bool muted, bool solo);
    void syncAudioOffset(const TabDocument &doc);
    void syncAudioCacheKey(const TabDocument &doc);
    bool isDirty(const TabDocument &current) const;

    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }
    bool hasMeasureClipboard() const { return m_measureClipboard.has_value(); }

    EditorCursor cursor() const { return m_cursor; }
    int cursorMeasure() const { return m_cursor.measure; }
    int cursorBeat() const { return m_cursor.beat; }
    int cursorString() const { return m_cursor.string; }

    void clearFretBuffer();
    void clampCursor(const TabDocument &doc, int trackIndex);
    bool setCursor(const TabDocument &doc, int trackIndex, int measure, int beat, int string);
    bool moveCursorLeft(const TabDocument &doc, int trackIndex);
    bool moveCursorRight(const TabDocument &doc, int trackIndex);
    bool moveCursorUp(const TabDocument &doc, int trackIndex);
    bool moveCursorDown(const TabDocument &doc, int trackIndex);

    bool undo(TabDocument &doc);
    bool redo(TabDocument &doc);

    bool enterFretDigit(TabDocument &doc, int trackIndex, int digit);
    bool clearNoteOrRest(TabDocument &doc, int trackIndex);
    bool setBeatDuration(TabDocument &doc, int trackIndex, int duration);
    bool toggleDotted(TabDocument &doc, int trackIndex);
    bool toggleTriplet(TabDocument &doc, int trackIndex);

    bool togglePalmMute(TabDocument &doc, int trackIndex);
    bool toggleHammerOn(TabDocument &doc, int trackIndex);
    bool toggleSlide(TabDocument &doc, int trackIndex);
    bool toggleBend(TabDocument &doc, int trackIndex);
    bool toggleVibrato(TabDocument &doc, int trackIndex);
    bool toggleTie(TabDocument &doc, int trackIndex);
    bool toggleGhost(TabDocument &doc, int trackIndex);

    bool toggleDrumHit(TabDocument &doc, int trackIndex);

    bool insertMeasureBefore(TabDocument &doc, int trackIndex, int measureIndex);
    bool insertMeasureAfter(TabDocument &doc, int trackIndex, int measureIndex);
    bool deleteMeasure(TabDocument &doc, int trackIndex, int measureIndex);
    bool copyMeasure(const TabDocument &doc, int trackIndex, int measureIndex);
    bool pasteMeasure(TabDocument &doc, int trackIndex, int measureIndex);

    bool updateProperties(TabDocument &doc,
                          int trackIndex,
                          int measureIndex,
                          const QString &title,
                          const QString &artist,
                          int measureTempo,
                          int timeSigNum,
                          int timeSigDen,
                          const QString &trackName,
                          int instrument,
                          const QVector<int> &tuning,
                          bool isDrums);
    bool addTrack(TabDocument &doc,
                  const QString &name,
                  int instrument,
                  const QVector<int> &tuning,
                  bool isDrums,
                  int *newTrackIndexOut = nullptr);
    bool removeTrack(TabDocument &doc, int trackIndex, int *nextTrackIndexOut = nullptr);

signals:
    void cursorChanged();
    void stateChanged();

private:
    struct UndoEntry {
        bool isMeasureScoped = false;
        int trackIndex = 0;
        int measureIndex = 0;
        Measure beforeMeasure;
        Measure afterMeasure;
        TabDocument beforeDoc;
        TabDocument afterDoc;
        EditorCursor beforeCursor;
        EditorCursor afterCursor;
    };

    static int trackStringCount(const Track &track);
    static Measure createEmptyMeasureLike(const Measure &reference);
    static Beat ensureBeat(Measure &measure, int beatIndex);
    static int nextDrumMidiForLane(int lane, int currentMidi);
    static int noteIndexOnString(const Beat &beat, int stringIndex);

    void pushUndoEntry(UndoEntry entry);
    bool applyMeasureEdit(TabDocument &doc, int trackIndex, int measureIndex, const Measure &nextMeasure, const EditorCursor &beforeCursor, bool coalesceFret = false);
    bool applyDocumentEdit(TabDocument &doc, const TabDocument &nextDoc, const EditorCursor &beforeCursor, const EditorCursor &afterCursor);
    bool toggleNoteFlag(TabDocument &doc, int trackIndex, void (*mutator)(Note &));

    TabDocument m_savedSnapshot;
    EditorCursor m_cursor;
    QVector<UndoEntry> m_undoStack;
    QVector<UndoEntry> m_redoStack;
    std::optional<Measure> m_measureClipboard;

    bool m_fretBufferActive = false;
    int m_fretBufferDigit = 0;
    EditorCursor m_fretBufferCursor;
    QTimer m_fretBufferTimer;
};
