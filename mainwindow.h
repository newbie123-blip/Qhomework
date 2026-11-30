#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QImage>
#include <QString>

class QAction;
class QEvent;
class QMenu;
class QToolBar;
class QScrollArea;
class QLabel;
class QSlider;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

protected:
    // Ctrl + mouse wheel = zoom (installed on the scroll area's viewport)
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    // File
    void onOpenImage();
    void onSaveAs();

    // Image
    void onZoomIn();
    void onZoomOut();
    void onActualSize();
    void onFitToWindow();
    void onRotateLeft();
    void onRotateRight();
    void onRotateCustom();

    // Edit
    void onRestoreOriginal();

private:
    void setupActions();
    void setupMenus();
    void setupToolBar();
    void setupWorkspace();
    void setupStatusBar();

    bool loadImageFile(const QString &path);   // returns false on any failure
    void showPlaceholder();                    // empty workspace
    void refreshDisplay();                     // redraw image at current zoom
    void setZoom(double factor);               // clamp + redraw + sync controls
    void syncZoomControls();                   // slider / percent label
    void rotateImage(double angle);            // clockwise, in degrees
    void updateActionStates();                 // enable / disable by image state

    // Menus
    QMenu *fileMenu = nullptr;
    QMenu *imageMenu = nullptr;
    QMenu *editMenu = nullptr;

    // ToolBar
    QToolBar *mainToolBar = nullptr;

    // Actions
    QAction *openAct = nullptr;
    QAction *saveAsAct = nullptr;
    QAction *exitAct = nullptr;
    QAction *zoomInAct = nullptr;
    QAction *zoomOutAct = nullptr;
    QAction *actualSizeAct = nullptr;
    QAction *fitAct = nullptr;
    QAction *rotateLeftAct = nullptr;
    QAction *rotateRightAct = nullptr;
    QAction *rotateCustomAct = nullptr;
    QAction *restoreAct = nullptr;

    // Central workspace
    QScrollArea *scrollArea = nullptr;
    QLabel *imageLabel = nullptr;

    // Status bar indicators
    QLabel *messageLabel = nullptr;
    QSlider *zoomSlider = nullptr;
    QLabel *zoomLabel = nullptr;
    QLabel *sizeLabel = nullptr;

    // Image state
    QImage originalImage;       // as loaded from disk (for Restore Original)
    QImage currentImage;        // after rotation (this is what gets saved)
    QString currentFilePath;
    QString lastDirectory;
    double zoomFactor = 1.0;
};

#endif // MAINWINDOW_H
