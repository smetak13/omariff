#include "tabeditor.h"

#include <algorithm>
#include <array>

namespace {

bool isValidTimeSigDen(int den) {
    return den == 1 || den == 2 || den == 4 || den == 8 || den == 16;
}

bool isValidDuration(int dur) {
    return dur == 1 || dur == 2 || dur == 4 || dur == 8 || dur == 16 || dur == 32;
}

}

TabEditor::TabEditor(QObject *parent)
    : QObject(parent) {
    m_fretBufferTimer.setSingleShot(true);
    m_fretBufferTimer.setInterval(FretBufferTimeoutMs);
    connect(&m_fretBufferTimer, &QTimer::timeout, this, &TabEditor::clearFretBuffer);
}

int TabEditor::trackStringCount(const Track &track) {
    if (track.isDrums)
        return 6;
    if (track.tuning.isEmpty())
        return 6;
    return std::clamp(static_cast<int>(track.tuning.size()), 4, 8);
}

Measure TabEditor::createEmptyMeasureLike(const Measure &reference) {
    Measure m;
    m.tempo = std::clamp(reference.tempo > 0 ? reference.tempo : 120, 20, 320);
    m.timeSigNum = std::clamp(reference.timeSigNum > 0 ? reference.timeSigNum : 4, 1, 16);
    m.timeSigDen = isValidTimeSigDen(reference.timeSigDen) ? reference.timeSigDen : 4;
    m.beats.reserve(m.timeSigNum);
    for (int i = 0; i < m.timeSigNum; ++i) {
        Beat b;
        b.duration = m.timeSigDen;
        b.rest = true;
        m.beats.append(b);
    }
    return m;
}

Beat TabEditor::ensureBeat(Measure &measure, int beatIndex) {
    if (measure.beats.isEmpty()) {
        Beat b;
        b.duration = isValidTimeSigDen(measure.timeSigDen) ? measure.timeSigDen : 4;
        b.rest = true;
        measure.beats.append(b);
    }
    const int idx = std::clamp(beatIndex, 0, static_cast<int>(measure.beats.size()) - 1);
    return measure.beats[idx];
}

int TabEditor::nextDrumMidiForLane(int lane, int currentMidi) {
    static constexpr std::array<int, 2> kCrash = {49, 57};
    static constexpr std::array<int, 2> kRide = {51, 53};
    static constexpr std::array<int, 3> kHiHat = {42, 46, 44};
    static constexpr std::array<int, 3> kToms = {48, 45, 41};

    auto cycle = [currentMidi](const auto &values) -> int {
        if (currentMidi < 0)
            return values[0];
        for (size_t i = 0; i < values.size(); ++i) {
            if (values[i] == currentMidi)
                return (i + 1 < values.size()) ? values[i + 1] : -1;
        }
        return -1;
    };

    switch (std::clamp(lane, 0, 5)) {
    case 0: return cycle(kCrash);
    case 1: return cycle(kRide);
    case 2: return cycle(kHiHat);
    case 3: return currentMidi < 0 ? 38 : -1;
    case 4: return cycle(kToms);
    case 5: return currentMidi < 0 ? 36 : -1;
    default: return -1;
    }
}

int TabEditor::noteIndexOnString(const Beat &beat, int stringIndex) {
    for (int i = 0; i < beat.notes.size(); ++i) {
        if (beat.notes[i].string == stringIndex)
            return i;
    }
    return -1;
}

void TabEditor::resetForDocument(const TabDocument &doc) {
    m_savedSnapshot = doc;
    m_undoStack.clear();
    m_redoStack.clear();
    m_cursor = EditorCursor{};
    clearFretBuffer();
    emit cursorChanged();
    emit stateChanged();
}

void TabEditor::markSaved(const TabDocument &doc) {
    m_savedSnapshot = doc;
    emit stateChanged();
}

void TabEditor::updateSavedFavorite(bool favorite) {
    m_savedSnapshot.isFavorite = favorite;
    emit stateChanged();
}

void TabEditor::updateSavedTrackMix(int trackIndex, double volume, bool muted, bool solo) {
    if (trackIndex < 0 || trackIndex >= m_savedSnapshot.tracks.size())
        return;
    Track &t = m_savedSnapshot.tracks[trackIndex];
    t.volume = volume;
    t.muted = muted;
    t.solo = solo;
}

void TabEditor::syncAudioOffset(const TabDocument &doc) {
    m_savedSnapshot.hasAudioOffset = doc.hasAudioOffset;
    m_savedSnapshot.audioOffsetMs = doc.audioOffsetMs;
}

void TabEditor::syncAudioCacheKey(const TabDocument &doc) {
    m_savedSnapshot.audioCacheKey = doc.audioCacheKey;
}

bool TabEditor::isDirty(const TabDocument &current) const {
    if (!current.isValid())
        return false;
    return current != m_savedSnapshot;
}

void TabEditor::clearFretBuffer() {
    m_fretBufferTimer.stop();
    m_fretBufferActive = false;
    m_fretBufferDigit = 0;
}

void TabEditor::clampCursor(const TabDocument &doc, int trackIndex) {
    EditorCursor next = m_cursor;
    if (trackIndex < 0 || trackIndex >= doc.tracks.size()) {
        next = EditorCursor{};
    } else {
        const Track &track = doc.tracks[trackIndex];
        if (track.measures.isEmpty()) {
            next.measure = 0;
            next.beat = 0;
        } else {
            next.measure = std::clamp(next.measure, 0, static_cast<int>(track.measures.size()) - 1);
            const int beatCount = static_cast<int>(track.measures[next.measure].beats.size());
            next.beat = beatCount > 0 ? std::clamp(next.beat, 0, beatCount - 1) : 0;
        }
        next.string = std::clamp(next.string, 0, trackStringCount(track) - 1);
    }
    if (next == m_cursor)
        return;
    clearFretBuffer();
    m_cursor = next;
    emit cursorChanged();
}

bool TabEditor::setCursor(const TabDocument &doc, int trackIndex, int measure, int beat, int string) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.measures.isEmpty())
        return false;
    EditorCursor next;
    next.measure = std::clamp(measure, 0, static_cast<int>(track.measures.size()) - 1);
    const int beatCount = static_cast<int>(track.measures[next.measure].beats.size());
    next.beat = beatCount > 0 ? std::clamp(beat, 0, beatCount - 1) : 0;
    next.string = std::clamp(string, 0, trackStringCount(track) - 1);
    if (next == m_cursor)
        return false;
    clearFretBuffer();
    m_cursor = next;
    emit cursorChanged();
    return true;
}

bool TabEditor::moveCursorLeft(const TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.measures.isEmpty())
        return false;
    clampCursor(doc, trackIndex);
    if (m_cursor.beat > 0)
        return setCursor(doc, trackIndex, m_cursor.measure, m_cursor.beat - 1, m_cursor.string);
    if (m_cursor.measure > 0) {
        const int prevM = m_cursor.measure - 1;
        const int prevBeats = static_cast<int>(track.measures[prevM].beats.size());
        return setCursor(doc, trackIndex, prevM, std::max(0, prevBeats - 1), m_cursor.string);
    }
    return false;
}

bool TabEditor::moveCursorRight(const TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.measures.isEmpty())
        return false;
    clampCursor(doc, trackIndex);
    const int beatCount = static_cast<int>(track.measures[m_cursor.measure].beats.size());
    if (m_cursor.beat + 1 < beatCount)
        return setCursor(doc, trackIndex, m_cursor.measure, m_cursor.beat + 1, m_cursor.string);
    if (m_cursor.measure + 1 < track.measures.size())
        return setCursor(doc, trackIndex, m_cursor.measure + 1, 0, m_cursor.string);
    return false;
}

bool TabEditor::moveCursorUp(const TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    clampCursor(doc, trackIndex);
    if (m_cursor.string <= 0)
        return false;
    return setCursor(doc, trackIndex, m_cursor.measure, m_cursor.beat, m_cursor.string - 1);
}

bool TabEditor::moveCursorDown(const TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    clampCursor(doc, trackIndex);
    if (m_cursor.string + 1 >= trackStringCount(track))
        return false;
    return setCursor(doc, trackIndex, m_cursor.measure, m_cursor.beat, m_cursor.string + 1);
}

void TabEditor::pushUndoEntry(UndoEntry entry) {
    m_undoStack.append(std::move(entry));
    if (m_undoStack.size() > MaxUndoSteps)
        m_undoStack.removeFirst();
    m_redoStack.clear();
}

bool TabEditor::applyMeasureEdit(TabDocument &doc,
                                 int trackIndex,
                                 int measureIndex,
                                 const Measure &nextMeasure,
                                 const EditorCursor &beforeCursor,
                                 bool coalesceFret) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    Track &track = doc.tracks[trackIndex];
    if (measureIndex < 0 || measureIndex >= track.measures.size())
        return false;
    if (track.measures[measureIndex] == nextMeasure)
        return false;

    if (coalesceFret && !m_undoStack.isEmpty()) {
        UndoEntry &top = m_undoStack.last();
        if (top.isMeasureScoped && top.trackIndex == trackIndex && top.measureIndex == measureIndex
            && top.afterCursor == m_cursor) {
            top.afterMeasure = nextMeasure;
            track.measures[measureIndex] = nextMeasure;
            m_redoStack.clear();
            emit stateChanged();
            return true;
        }
    }

    UndoEntry entry;
    entry.isMeasureScoped = true;
    entry.trackIndex = trackIndex;
    entry.measureIndex = measureIndex;
    entry.beforeMeasure = track.measures[measureIndex];
    entry.afterMeasure = nextMeasure;
    entry.beforeCursor = beforeCursor;
    entry.afterCursor = m_cursor;

    track.measures[measureIndex] = nextMeasure;
    pushUndoEntry(std::move(entry));
    emit stateChanged();
    return true;
}

bool TabEditor::applyDocumentEdit(TabDocument &doc,
                                  const TabDocument &nextDoc,
                                  const EditorCursor &beforeCursor,
                                  const EditorCursor &afterCursor) {
    if (doc == nextDoc)
        return false;
    clearFretBuffer();

    UndoEntry entry;
    entry.isMeasureScoped = false;
    entry.beforeDoc = doc;
    entry.afterDoc = nextDoc;
    entry.beforeCursor = beforeCursor;
    entry.afterCursor = afterCursor;

    doc = nextDoc;
    m_cursor = afterCursor;
    pushUndoEntry(std::move(entry));
    emit cursorChanged();
    emit stateChanged();
    return true;
}

bool TabEditor::undo(TabDocument &doc) {
    if (m_undoStack.isEmpty())
        return false;
    clearFretBuffer();

    UndoEntry entry = m_undoStack.takeLast();
    if (entry.isMeasureScoped) {
        if (entry.trackIndex >= 0 && entry.trackIndex < doc.tracks.size()
            && entry.measureIndex >= 0 && entry.measureIndex < doc.tracks[entry.trackIndex].measures.size()) {
            doc.tracks[entry.trackIndex].measures[entry.measureIndex] = entry.beforeMeasure;
        }
    } else {
        doc = entry.beforeDoc;
    }

    const bool cursorMoved = !(m_cursor == entry.beforeCursor);
    m_cursor = entry.beforeCursor;
    m_redoStack.append(std::move(entry));
    if (cursorMoved)
        emit cursorChanged();
    emit stateChanged();
    return true;
}

bool TabEditor::redo(TabDocument &doc) {
    if (m_redoStack.isEmpty())
        return false;
    clearFretBuffer();

    UndoEntry entry = m_redoStack.takeLast();
    if (entry.isMeasureScoped) {
        if (entry.trackIndex >= 0 && entry.trackIndex < doc.tracks.size()
            && entry.measureIndex >= 0 && entry.measureIndex < doc.tracks[entry.trackIndex].measures.size()) {
            doc.tracks[entry.trackIndex].measures[entry.measureIndex] = entry.afterMeasure;
        }
    } else {
        doc = entry.afterDoc;
    }

    const bool cursorMoved = !(m_cursor == entry.afterCursor);
    m_cursor = entry.afterCursor;
    m_undoStack.append(std::move(entry));
    if (cursorMoved)
        emit cursorChanged();
    emit stateChanged();
    return true;
}

bool TabEditor::enterFretDigit(TabDocument &doc, int trackIndex, int digit) {
    if (digit < 0 || digit > 9)
        return false;
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.isDrums || track.measures.isEmpty())
        return false;

    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    Beat &beat = nextMeasure.beats[beatIdx];

    int fret = digit;
    bool coalesce = false;
    bool startNextBuffer = (digit <= 2);

    if (m_fretBufferActive && m_fretBufferCursor == m_cursor) {
        const int combined = m_fretBufferDigit * 10 + digit;
        if (combined <= MaxFret) {
            fret = combined;
            coalesce = true;
            startNextBuffer = false;
        }
    }

    beat.rest = false;
    const int idx = noteIndexOnString(beat, m_cursor.string);
    if (idx >= 0) {
        beat.notes[idx].fret = fret;
        beat.notes[idx].dead = false;
    } else {
        Note n;
        n.string = m_cursor.string;
        n.fret = fret;
        beat.notes.append(n);
        std::sort(beat.notes.begin(), beat.notes.end(), [](const Note &a, const Note &b) {
            return a.string < b.string;
        });
    }

    const bool changed = applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor, coalesce);
    if (startNextBuffer) {
        m_fretBufferActive = true;
        m_fretBufferDigit = digit;
        m_fretBufferCursor = m_cursor;
        m_fretBufferTimer.start();
    } else {
        clearFretBuffer();
    }
    return changed;
}

bool TabEditor::clearNoteOrRest(TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.measures.isEmpty())
        return false;

    clearFretBuffer();
    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    Beat &beat = nextMeasure.beats[beatIdx];

    const int idx = noteIndexOnString(beat, m_cursor.string);
    if (idx >= 0) {
        beat.notes.removeAt(idx);
        if (beat.notes.isEmpty())
            beat.rest = true;
    } else if (beat.notes.isEmpty()) {
        beat.rest = true;
    } else {
        return false;
    }

    return applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor);
}

bool TabEditor::setBeatDuration(TabDocument &doc, int trackIndex, int duration) {
    if (!isValidDuration(duration))
        return false;
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.measures.isEmpty())
        return false;

    clearFretBuffer();
    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    nextMeasure.beats[beatIdx].duration = duration;
    return applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor);
}

bool TabEditor::toggleDotted(TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.measures.isEmpty())
        return false;

    clearFretBuffer();
    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    nextMeasure.beats[beatIdx].dotted = !nextMeasure.beats[beatIdx].dotted;
    return applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor);
}

bool TabEditor::toggleTriplet(TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.measures.isEmpty())
        return false;

    clearFretBuffer();
    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    Beat &beat = nextMeasure.beats[beatIdx];
    beat.tuplet = (beat.tuplet == 3) ? 0 : 3;
    return applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor);
}

bool TabEditor::togglePalmMute(TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.isDrums || track.measures.isEmpty())
        return false;

    clearFretBuffer();
    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    nextMeasure.beats[beatIdx].palmMute = !nextMeasure.beats[beatIdx].palmMute;
    return applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor);
}

bool TabEditor::toggleNoteFlag(TabDocument &doc, int trackIndex, void (*mutator)(Note &)) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (track.isDrums || track.measures.isEmpty())
        return false;

    clearFretBuffer();
    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    Beat &beat = nextMeasure.beats[beatIdx];
    const int idx = noteIndexOnString(beat, m_cursor.string);
    if (idx < 0)
        return false;
    mutator(beat.notes[idx]);
    return applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor);
}

bool TabEditor::toggleHammerOn(TabDocument &doc, int trackIndex) {
    return toggleNoteFlag(doc, trackIndex, [](Note &n) {
        n.hammerOn = !n.hammerOn;
    });
}

bool TabEditor::toggleSlide(TabDocument &doc, int trackIndex) {
    return toggleNoteFlag(doc, trackIndex, [](Note &n) {
        n.slide = !n.slide;
        n.slideType = n.slide ? 1 : 0;
    });
}

bool TabEditor::toggleBend(TabDocument &doc, int trackIndex) {
    return toggleNoteFlag(doc, trackIndex, [](Note &n) {
        n.bend = !n.bend;
        n.bendValue = n.bend ? 100 : 0;
    });
}

bool TabEditor::toggleVibrato(TabDocument &doc, int trackIndex) {
    return toggleNoteFlag(doc, trackIndex, [](Note &n) {
        n.vibrato = !n.vibrato;
    });
}

bool TabEditor::toggleTie(TabDocument &doc, int trackIndex) {
    return toggleNoteFlag(doc, trackIndex, [](Note &n) {
        n.tie = !n.tie;
    });
}

bool TabEditor::toggleGhost(TabDocument &doc, int trackIndex) {
    return toggleNoteFlag(doc, trackIndex, [](Note &n) {
        n.ghost = !n.ghost;
    });
}

bool TabEditor::toggleDrumHit(TabDocument &doc, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (!track.isDrums || track.measures.isEmpty())
        return false;

    clearFretBuffer();
    clampCursor(doc, trackIndex);
    const EditorCursor beforeCursor = m_cursor;
    Measure nextMeasure = track.measures[m_cursor.measure];
    ensureBeat(nextMeasure, m_cursor.beat);
    const int beatIdx = std::clamp(m_cursor.beat, 0, static_cast<int>(nextMeasure.beats.size()) - 1);
    Beat &beat = nextMeasure.beats[beatIdx];

    const int lane = std::clamp(m_cursor.string, 0, 5);
    const int idx = noteIndexOnString(beat, lane);
    const int currentMidi = idx >= 0 ? beat.notes[idx].fret : -1;
    const int nextMidi = nextDrumMidiForLane(lane, currentMidi);

    if (nextMidi < 0) {
        if (idx >= 0)
            beat.notes.removeAt(idx);
        if (beat.notes.isEmpty())
            beat.rest = true;
    } else if (idx >= 0) {
        beat.notes[idx].fret = nextMidi;
        beat.rest = false;
    } else {
        Note n;
        n.string = lane;
        n.fret = nextMidi;
        beat.notes.append(n);
        std::sort(beat.notes.begin(), beat.notes.end(), [](const Note &a, const Note &b) {
            return a.string < b.string;
        });
        beat.rest = false;
    }

    return applyMeasureEdit(doc, trackIndex, m_cursor.measure, nextMeasure, beforeCursor);
}

bool TabEditor::insertMeasureBefore(TabDocument &doc, int trackIndex, int measureIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &activeTrack = doc.tracks[trackIndex];
    if (activeTrack.measures.isEmpty())
        return false;
    const int safeIdx = std::clamp(measureIndex, 0, static_cast<int>(activeTrack.measures.size()) - 1);
    const Measure refMeasure = activeTrack.measures[safeIdx];
    const EditorCursor beforeCursor = m_cursor;

    TabDocument nextDoc = doc;
    for (Track &t : nextDoc.tracks) {
        const int pos = std::clamp(safeIdx, 0, static_cast<int>(t.measures.size()));
        const Measure base = (pos < t.measures.size())
            ? t.measures[pos]
            : (t.measures.isEmpty() ? refMeasure : t.measures.last());
        t.measures.insert(pos, createEmptyMeasureLike(base));
    }

    EditorCursor afterCursor = m_cursor;
    afterCursor.measure = safeIdx;
    afterCursor.beat = 0;
    return applyDocumentEdit(doc, nextDoc, beforeCursor, afterCursor);
}

bool TabEditor::insertMeasureAfter(TabDocument &doc, int trackIndex, int measureIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &activeTrack = doc.tracks[trackIndex];
    if (activeTrack.measures.isEmpty())
        return false;
    const int safeIdx = std::clamp(measureIndex, 0, static_cast<int>(activeTrack.measures.size()) - 1);
    const int insertPos = safeIdx + 1;
    const Measure refMeasure = activeTrack.measures[safeIdx];
    const EditorCursor beforeCursor = m_cursor;

    TabDocument nextDoc = doc;
    for (Track &t : nextDoc.tracks) {
        const int pos = std::clamp(insertPos, 0, static_cast<int>(t.measures.size()));
        const Measure base = (safeIdx < t.measures.size())
            ? t.measures[safeIdx]
            : (t.measures.isEmpty() ? refMeasure : t.measures.last());
        t.measures.insert(pos, createEmptyMeasureLike(base));
    }

    EditorCursor afterCursor = m_cursor;
    afterCursor.measure = insertPos;
    afterCursor.beat = 0;
    return applyDocumentEdit(doc, nextDoc, beforeCursor, afterCursor);
}

bool TabEditor::deleteMeasure(TabDocument &doc, int trackIndex, int measureIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &activeTrack = doc.tracks[trackIndex];
    if (activeTrack.measures.size() <= 1)
        return false;
    const int safeIdx = std::clamp(measureIndex, 0, static_cast<int>(activeTrack.measures.size()) - 1);
    const EditorCursor beforeCursor = m_cursor;

    TabDocument nextDoc = doc;
    for (Track &t : nextDoc.tracks) {
        if (t.measures.size() > 1 && safeIdx < t.measures.size())
            t.measures.removeAt(safeIdx);
    }

    const int remaining = static_cast<int>(nextDoc.tracks[trackIndex].measures.size());
    EditorCursor afterCursor = m_cursor;
    afterCursor.measure = std::clamp(safeIdx, 0, std::max(0, remaining - 1));
    afterCursor.beat = 0;
    return applyDocumentEdit(doc, nextDoc, beforeCursor, afterCursor);
}

bool TabEditor::copyMeasure(const TabDocument &doc, int trackIndex, int measureIndex) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (measureIndex < 0 || measureIndex >= track.measures.size())
        return false;
    m_measureClipboard = track.measures[measureIndex];
    emit stateChanged();
    return true;
}

bool TabEditor::pasteMeasure(TabDocument &doc, int trackIndex, int measureIndex) {
    if (!m_measureClipboard.has_value())
        return false;
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;
    const Track &track = doc.tracks[trackIndex];
    if (measureIndex < 0 || measureIndex >= track.measures.size())
        return false;

    clearFretBuffer();
    const EditorCursor beforeCursor = m_cursor;
    m_cursor.measure = measureIndex;
    const int beatCount = static_cast<int>(m_measureClipboard->beats.size());
    m_cursor.beat = beatCount > 0 ? std::clamp(m_cursor.beat, 0, beatCount - 1) : 0;
    return applyMeasureEdit(doc, trackIndex, measureIndex, *m_measureClipboard, beforeCursor);
}

bool TabEditor::updateProperties(TabDocument &doc,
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
                                 bool isDrums) {
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;

    const EditorCursor beforeCursor = m_cursor;
    TabDocument nextDoc = doc;

    const QString trimmedTitle = title.trimmed();
    nextDoc.title = trimmedTitle.isEmpty() ? QStringLiteral("Untitled Tab") : trimmedTitle;
    nextDoc.artist = artist.trimmed();

    Track &track = nextDoc.tracks[trackIndex];
    const QString trimmedName = trackName.trimmed();
    if (!trimmedName.isEmpty())
        track.name = trimmedName;
    track.isDrums = isDrums;
    track.instrument = isDrums ? 0 : std::clamp(instrument, 0, 127);
    if (isDrums) {
        track.tuning.clear();
    } else if (!tuning.isEmpty()) {
        track.tuning.clear();
        track.tuning.reserve(std::min<qsizetype>(tuning.size(), 8));
        for (qsizetype i = 0; i < std::min<qsizetype>(tuning.size(), 8); ++i)
            track.tuning.append(std::clamp(tuning[i], 12, 108));
    }

    const int safeTempo = std::clamp(measureTempo, 20, 320);
    const int safeNum = std::clamp(timeSigNum, 1, 16);
    const int safeDen = isValidTimeSigDen(timeSigDen) ? timeSigDen : 4;

    if (!track.measures.isEmpty()) {
        const int safeMeasure = std::clamp(measureIndex, 0, static_cast<int>(track.measures.size()) - 1);
        const int oldTempo = track.measures[safeMeasure].tempo;
        int tempoSpanEnd = safeMeasure;
        if (safeTempo != oldTempo) {
            while (tempoSpanEnd + 1 < track.measures.size()
                   && track.measures[tempoSpanEnd + 1].tempo == oldTempo) {
                ++tempoSpanEnd;
            }
        }
        for (Track &t : nextDoc.tracks) {
            for (int m = safeMeasure; m <= tempoSpanEnd && m < t.measures.size(); ++m)
                t.measures[m].tempo = safeTempo;
            if (safeMeasure < t.measures.size()) {
                t.measures[safeMeasure].timeSigNum = safeNum;
                t.measures[safeMeasure].timeSigDen = safeDen;
            }
        }
    }

    EditorCursor afterCursor = m_cursor;
    afterCursor.string = std::clamp(afterCursor.string, 0, trackStringCount(track) - 1);
    return applyDocumentEdit(doc, nextDoc, beforeCursor, afterCursor);
}

bool TabEditor::addTrack(TabDocument &doc,
                         const QString &name,
                         int instrument,
                         const QVector<int> &tuning,
                         bool isDrums,
                         int *newTrackIndexOut) {
    if (!doc.isValid())
        return false;

    const EditorCursor beforeCursor = m_cursor;
    TabDocument nextDoc = doc;

    Track newTrack;
    newTrack.name = name.trimmed().isEmpty()
        ? (isDrums ? QStringLiteral("Drums") : QStringLiteral("Track %1").arg(nextDoc.tracks.size() + 1))
        : name.trimmed();
    newTrack.isDrums = isDrums;
    newTrack.instrument = isDrums ? 0 : std::clamp(instrument, 0, 127);
    if (!isDrums) {
        if (tuning.isEmpty())
            newTrack.tuning = {64, 59, 55, 50, 45, 40};
        else
            newTrack.tuning = tuning;
    }

    if (!nextDoc.tracks.isEmpty() && !nextDoc.tracks.first().measures.isEmpty()) {
        const Track &ref = nextDoc.tracks.first();
        newTrack.measures.reserve(ref.measures.size());
        for (const Measure &rm : ref.measures)
            newTrack.measures.append(createEmptyMeasureLike(rm));
    } else {
        Measure def;
        def.tempo = 120;
        def.timeSigNum = 4;
        def.timeSigDen = 4;
        for (int i = 0; i < 4; ++i)
            newTrack.measures.append(createEmptyMeasureLike(def));
    }

    nextDoc.tracks.append(newTrack);
    const int newIdx = static_cast<int>(nextDoc.tracks.size()) - 1;
    if (newTrackIndexOut)
        *newTrackIndexOut = newIdx;

    EditorCursor afterCursor;
    afterCursor.measure = std::clamp(m_cursor.measure, 0, std::max(0, static_cast<int>(newTrack.measures.size()) - 1));
    afterCursor.beat = 0;
    afterCursor.string = 0;
    return applyDocumentEdit(doc, nextDoc, beforeCursor, afterCursor);
}

bool TabEditor::removeTrack(TabDocument &doc, int trackIndex, int *nextTrackIndexOut) {
    if (doc.tracks.size() <= 1)
        return false;
    if (trackIndex < 0 || trackIndex >= doc.tracks.size())
        return false;

    const EditorCursor beforeCursor = m_cursor;
    TabDocument nextDoc = doc;
    nextDoc.tracks.removeAt(trackIndex);

    const int nextIdx = std::clamp(trackIndex, 0, static_cast<int>(nextDoc.tracks.size()) - 1);
    if (nextTrackIndexOut)
        *nextTrackIndexOut = nextIdx;

    const Track &remaining = nextDoc.tracks[nextIdx];
    EditorCursor afterCursor;
    afterCursor.measure = std::clamp(m_cursor.measure, 0, std::max(0, static_cast<int>(remaining.measures.size()) - 1));
    afterCursor.beat = 0;
    afterCursor.string = std::clamp(m_cursor.string, 0, trackStringCount(remaining) - 1);
    return applyDocumentEdit(doc, nextDoc, beforeCursor, afterCursor);
}
