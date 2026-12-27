#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

#include "library.h"
#include "tabmodel.h"

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentView READ currentView NOTIFY currentViewChanged)
    Q_PROPERTY(QVariantList favoriteTabs READ favoriteTabs NOTIFY favoriteTabsChanged)
    Q_PROPERTY(QVariantList myTabs READ myTabs NOTIFY myTabsChanged)
    Q_PROPERTY(QVariantList recentTabs READ recentTabs NOTIFY recentTabsChanged)
    Q_PROPERTY(QVariantList tuningPresets READ tuningPresets CONSTANT)
    Q_PROPERTY(bool hasCurrentTab READ hasCurrentTab NOTIFY currentTabChanged)
    Q_PROPERTY(QString currentTabId READ currentTabId NOTIFY currentTabChanged)
    Q_PROPERTY(QString currentTabTitle READ currentTabTitle NOTIFY currentTabChanged)
    Q_PROPERTY(QString currentTabArtist READ currentTabArtist NOTIFY currentTabChanged)
    Q_PROPERTY(bool currentTabIsFavorite READ currentTabIsFavorite NOTIFY currentTabChanged)
    Q_PROPERTY(bool currentTabIsCustom READ currentTabIsCustom NOTIFY currentTabChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit Backend(QObject *parent = nullptr);

    QString currentView() const { return m_currentView; }
    QVariantList favoriteTabs() const { return m_library.favoriteTabs(); }
    QVariantList myTabs() const { return m_library.myTabs(); }
    QVariantList recentTabs() const { return m_library.recentTabs(); }
    QVariantList tuningPresets() const;

    bool hasCurrentTab() const { return m_currentTab.isValid(); }
    QString currentTabId() const { return m_currentTab.id; }
    QString currentTabTitle() const { return m_currentTab.title; }
    QString currentTabArtist() const { return m_currentTab.artist; }
    bool currentTabIsFavorite() const { return m_currentTab.isFavorite; }
    bool currentTabIsCustom() const { return m_currentTab.isCustom; }
    QString errorMessage() const { return m_errorMessage; }

    Q_INVOKABLE void showHome();
    Q_INVOKABLE void showPlayer();
    Q_INVOKABLE bool openLocalTab(const QString &id);
    Q_INVOKABLE void toggleFavorite(const QString &id = QString());
    Q_INVOKABLE bool saveCurrentTab();
    Q_INVOKABLE bool deleteLocalTab(const QString &id);
    Q_INVOKABLE bool createNewTab(const QString &title,
                                  const QString &artist,
                                  int tempo,
                                  int timeSigNum,
                                  int timeSigDen,
                                  int instrument,
                                  const QVariantList &tuning,
                                  bool isDrums);
    Q_INVOKABLE QString tuningLabel(const QVariantList &tuning, int transposeSemitones = 0) const;
    Q_INVOKABLE void clearError();

    const TabDocument &currentDocument() const { return m_currentTab; }
    TabDocument &currentDocument() { return m_currentTab; }
    Library &library() { return m_library; }
    void openDocument(const TabDocument &doc);

signals:
    void currentViewChanged();
    void favoriteTabsChanged();
    void myTabsChanged();
    void recentTabsChanged();
    void currentTabChanged();
    void errorMessageChanged();

private:
    void setCurrentView(const QString &view);
    void setErrorMessage(const QString &message);

    QString m_currentView = QStringLiteral("home");
    Library m_library;
    TabDocument m_currentTab;
    QString m_errorMessage;
};
