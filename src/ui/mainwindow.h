#pragma once

#include "app/update_checker.h"
#include "app/key_entry_server.h"
#include "app/secret_store.h"
#include "app/surface_scan.h"
#include "core/index.h"

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

#include <QElapsedTimer>
#include <QMainWindow>
#include <QPalette>

class QAction;
class QColor;
class QDragEnterEvent;
class QDropEvent;
class QGroupBox;
class KeyEntryDialog;
class QIcon;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QProgressBar;
class QShowEvent;
class QSpinBox;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    // Returns true when the legal agreement is in place (or was just given);
    // false means the user closed the Welcome dialog to exit.
    bool showWelcomeDialog();
    // Called once on GUI startup; shows the voluntary donation reminder when due.
    void maybeShowDonationNag();

protected:
    void showEvent(QShowEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void browseLibrary();
    void browseQuery();
    void startIndex();
    void stopIndex();
    void startSearch();
    void stopSearch();
    void openResult(QListWidgetItem* item);
    void viewFullscreen();
    void revealResult();
    void trashResult();
    void toggleTheme();
    void onUpdateCheckFinished(app::CheckOutcome outcome);
    void openKeyEntry();
    void startSurfaceScan();
    void onSurfaceScanFinished(const QString& error);
    // Runs the search-button click: local index search, or surface scan,
    // depending on the active mode.
    void runSearchOrSurface();

private:
    void tryLoadIndex(const QString& dir);
    void onIndexProgress(int done, int total, const QString& current);
    void onIndexFinished(bool ok, bool cancelled,
                         std::unique_ptr<core::ImageIndex> index,
                         const QString& error);
    void onSearchProgress(int done, int total);
    void onSearchFinished(bool ok, std::vector<core::SearchResult> results,
                          const QString& error);
    void renderResults(const std::vector<core::SearchResult>& results);
    void updateActions();
    void updateResultActions();
    QListWidgetItem* currentResult() const;
    void showPreview(const QString& path);
    void setBusy(bool busy);
    // Collapses the left panel to a query-image field + search button when
    // entering surface mode, and restores the Library panel when leaving it.
    void setSurfaceMode(bool on);
    bool surfaceMode() const { return surfaceMode_; }

    // Appends one provider's result batch to the grid as it arrives, so the
    // user sees matches streaming in provider-by-provider rather than after
    // the whole scan finishes.
    void appendSurfaceBatch(const std::vector<app::SurfaceResult>& batch);

    bool systemPrefersDark() const;
    void setDark(bool dark);
    void applyTheme();
    void applyThemeTo(QWidget* target) const;
    QString askForDirectory(const QString& title);
    QString askForFile(const QString& title, const QString& filter);
    void updateThemeGlyph();
    void updateResultIcons();
    static QIcon paintTrashGlyph(int logicalSize, const QColor& ink,
                                 const QColor& faded);
    void buildMenus();
    void showUpdateDialog(const QString &tag, const QString &url,
                          const QString &notes);
    void showAboutDialog();
    void showDonationDialog();
    void showPrivacyDialog();
    void showLegalNoticesDialog();
    void openExternal(const QString& url);
    void openIssuePage(const QString& title, const QString& body);
    void equalizePanelHeights();

    QGroupBox* libGroup_ = nullptr;
    QGroupBox* queryGroup_ = nullptr;
    QPalette desktopPalette_;
    bool panelsSized_ = false;
    QLineEdit* libEdit_ = nullptr;
    QLineEdit* queryEdit_ = nullptr;
    QPushButton* browseLibBtn_ = nullptr;
    QPushButton* browseQueryBtn_ = nullptr;
    QPushButton* indexBtn_ = nullptr;
    QPushButton* searchBtn_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QLabel* preview_ = nullptr;
    QLabel* stats_ = nullptr;
    QListWidget* results_ = nullptr;
    QPushButton* themeToggleBtn_ = nullptr;
    QPushButton* revealBtn_ = nullptr;
    QPushButton* trashBtn_ = nullptr;
    QSpinBox* thresholdSpin_ = nullptr;
    QLayout* thresholdRow_ = nullptr;
    QAction* indexAction_ = nullptr;
    QAction* queryAction_ = nullptr;
    app::UpdateChecker *updates_ = nullptr;
    // The bring-your-own-key page. The store is owned here rather than by the
    // server so future search code can read the same keys without the server
    // being alive.
    app::SecretStore secrets_;
    app::KeyEntryServer *keyServer_ = nullptr;
    // Created on first use and kept, so re-triggering the menu raises the same
    // window instead of starting another server or opening another tab.
    KeyEntryDialog *keyEntryDialog_ = nullptr;
    // The "Check for Updates Automatically" menu item. Kept so the opt-out can
    // be undone, and so the item's checkmark can be cleared when the dialog's
    // "never" button is pressed.
    QAction *autoUpdateAction_ = nullptr;
    QAction *surfaceScanAction_ = nullptr;
    // True when the left panel is collapsed to the query-image + search form.
    bool surfaceMode_ = false;
    bool updateCheckManual_ = false;
    bool updateCheckManualPending_ = false;

    bool darkMode_ = false;

    core::ImageIndex index_;
    std::thread worker_;
    std::thread searchWorker_;
    std::atomic<bool> cancel_{false};
    QElapsedTimer searchTimer_;
    bool indexing_ = false;
    bool searching_ = false;
};
