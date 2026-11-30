#include "mainwindow.h"

#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QToolBar>
#include <QScrollArea>
#include <QLabel>
#include <QSlider>
#include <QStatusBar>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QInputDialog>
#include <QImageReader>
#include <QKeySequence>
#include <QSignalBlocker>
#include <QStyle>
#include <QIcon>
#include <QPixmap>
#include <QPainter>
#include <QTransform>
#include <QWheelEvent>
#include <QEvent>
#include <QStringList>
#include <cmath>

namespace {
// Only these formats are accepted / written
const QStringList kSupportedFormats = { "png", "jpg", "jpeg", "bmp" };

constexpr double kMinZoom = 0.10;           // 10 %
constexpr double kMaxZoom = 4.00;           // 400 %
constexpr double kZoomStep = 1.25;          // one click of Zoom In / Zoom Out
constexpr qint64 kMaxZoomPixels = 60000000; // refuse zooming past ~60 MP (memory safety)

QIcon makeIcon(QStyle *appStyle, const QString &themeName, QStyle::StandardPixmap fallback)
{
    return QIcon::fromTheme(themeName, appStyle->standardIcon(fallback));
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupActions();
    setupMenus();
    setupToolBar();
    setupWorkspace();
    setupStatusBar();
    showPlaceholder();
    updateActionStates();
}

// ---------------------------------------------------------------- UI setup

void MainWindow::setupActions()
{
    QStyle *appStyle = style();

    // Small helper so every QAction is built the same way
    auto makeAction = [this](const QString &text,
                             const QString &tip,
                             const QIcon &icon,
                             const QKeySequence &key,
                             void (MainWindow::*slot)()) {
        QAction *act = new QAction(text, this);
        act->setStatusTip(tip);
        act->setIcon(icon);
        if (!key.isEmpty()) {
            act->setShortcut(key);
        }
        connect(act, &QAction::triggered, this, slot);
        return act;
    };

    // ---- File
    openAct = makeAction(tr("&Open Image..."), tr("Open a PNG / JPG / BMP image"),
                         makeIcon(appStyle, "document-open", QStyle::SP_DialogOpenButton),
                         QKeySequence::Open, &MainWindow::onOpenImage);

    saveAsAct = makeAction(tr("Save &As..."), tr("Save the current image to a new file"),
                           makeIcon(appStyle, "document-save-as", QStyle::SP_DialogSaveButton),
                           QKeySequence::SaveAs, &MainWindow::onSaveAs);

    exitAct = new QAction(tr("E&xit"), this);
    exitAct->setShortcut(QKeySequence::Quit);
    exitAct->setStatusTip(tr("Exit the application"));
    exitAct->setIcon(makeIcon(appStyle, "application-exit", QStyle::SP_DialogCloseButton));
    connect(exitAct, &QAction::triggered, this, &QWidget::close);

    // ---- Image: zoom
    zoomInAct = makeAction(tr("Zoom &In"), tr("Enlarge the image (Ctrl + wheel up)"),
                           makeIcon(appStyle, "zoom-in", QStyle::SP_ArrowUp),
                           QKeySequence::ZoomIn, &MainWindow::onZoomIn);

    zoomOutAct = makeAction(tr("Zoom &Out"), tr("Shrink the image (Ctrl + wheel down)"),
                            makeIcon(appStyle, "zoom-out", QStyle::SP_ArrowDown),
                            QKeySequence::ZoomOut, &MainWindow::onZoomOut);

    actualSizeAct = makeAction(tr("&Actual Size"), tr("Show the image at 100%"),
                               makeIcon(appStyle, "zoom-original", QStyle::SP_TitleBarNormalButton),
                               QKeySequence(QStringLiteral("Ctrl+0")), &MainWindow::onActualSize);

    fitAct = makeAction(tr("&Fit to Window"), tr("Scale the image to fit the window"),
                        makeIcon(appStyle, "zoom-fit-best", QStyle::SP_TitleBarMaxButton),
                        QKeySequence(QStringLiteral("Ctrl+9")), &MainWindow::onFitToWindow);

    // ---- Image: rotate
    rotateLeftAct = makeAction(tr("Rotate &Left 90"), tr("Rotate 90 degrees counter-clockwise"),
                               makeIcon(appStyle, "object-rotate-left", QStyle::SP_ArrowLeft),
                               QKeySequence(QStringLiteral("Ctrl+L")), &MainWindow::onRotateLeft);

    rotateRightAct = makeAction(tr("Rotate &Right 90"), tr("Rotate 90 degrees clockwise"),
                                makeIcon(appStyle, "object-rotate-right", QStyle::SP_ArrowRight),
                                QKeySequence(QStringLiteral("Ctrl+R")), &MainWindow::onRotateRight);

    rotateCustomAct = makeAction(tr("Rotate by &Angle..."), tr("Rotate by any angle"),
                                 makeIcon(appStyle, "transform-rotate", QStyle::SP_BrowserReload),
                                 QKeySequence(QStringLiteral("Ctrl+Shift+R")), &MainWindow::onRotateCustom);

    // ---- Edit
    restoreAct = makeAction(tr("&Restore Original"), tr("Discard rotation and zoom, reload the opened image"),
                            makeIcon(appStyle, "document-revert", QStyle::SP_DialogResetButton),
                            QKeySequence(QStringLiteral("Ctrl+Shift+Z")), &MainWindow::onRestoreOriginal);
}

void MainWindow::setupMenus()
{
    fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(openAct);
    fileMenu->addAction(saveAsAct);
    fileMenu->addSeparator();
    fileMenu->addAction(exitAct);

    imageMenu = menuBar()->addMenu(tr("&Image"));
    imageMenu->addAction(zoomInAct);
    imageMenu->addAction(zoomOutAct);
    imageMenu->addAction(actualSizeAct);
    imageMenu->addAction(fitAct);
    imageMenu->addSeparator();
    imageMenu->addAction(rotateLeftAct);
    imageMenu->addAction(rotateRightAct);
    imageMenu->addAction(rotateCustomAct);

    editMenu = menuBar()->addMenu(tr("&Edit"));
    editMenu->addAction(restoreAct);
}

void MainWindow::setupToolBar()
{
    mainToolBar = addToolBar(tr("Main ToolBar"));
    mainToolBar->setObjectName("mainToolBar");
    mainToolBar->setMovable(false);
    mainToolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    mainToolBar->addAction(openAct);
    mainToolBar->addAction(saveAsAct);
    mainToolBar->addSeparator();
    mainToolBar->addAction(zoomInAct);
    mainToolBar->addAction(zoomOutAct);
    mainToolBar->addAction(fitAct);
    mainToolBar->addSeparator();
    mainToolBar->addAction(rotateLeftAct);
    mainToolBar->addAction(rotateRightAct);
    mainToolBar->addSeparator();
    mainToolBar->addAction(exitAct);
}

void MainWindow::setupWorkspace()
{
    scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setAlignment(Qt::AlignCenter);
    scrollArea->setStyleSheet("QScrollArea { background-color: #1f2328; border: none; }");

    imageLabel = new QLabel(scrollArea);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setStyleSheet("QLabel { color: #7d8590; font-size: 22px; font-weight: bold; }");

    scrollArea->setWidget(imageLabel);
    setCentralWidget(scrollArea);

    // Needed for Ctrl + wheel zoom (the wheel event may land on either widget)
    scrollArea->viewport()->installEventFilter(this);
    imageLabel->installEventFilter(this);
}

void MainWindow::setupStatusBar()
{
    messageLabel = new QLabel(tr("Ready"), this);

    zoomSlider = new QSlider(Qt::Horizontal, this);
    zoomSlider->setRange(qRound(kMinZoom * 100), qRound(kMaxZoom * 100));
    zoomSlider->setValue(100);
    zoomSlider->setFixedWidth(150);
    zoomSlider->setToolTip(tr("Zoom"));
    connect(zoomSlider, &QSlider::valueChanged, this, [this](int percent) {
        setZoom(percent / 100.0);
    });

    zoomLabel = new QLabel(tr("100%"), this);
    zoomLabel->setMinimumWidth(48);
    zoomLabel->setAlignment(Qt::AlignCenter);

    sizeLabel = new QLabel(tr("0 x 0 px"), this);

    statusBar()->addWidget(messageLabel, 1);
    statusBar()->addPermanentWidget(zoomSlider);
    statusBar()->addPermanentWidget(zoomLabel);
    statusBar()->addPermanentWidget(sizeLabel);
}

// ---------------------------------------------------------------- display

void MainWindow::showPlaceholder()
{
    imageLabel->setPixmap(QPixmap());
    imageLabel->setText(tr("No image loaded\nFile > Open Image..."));
    sizeLabel->setText(tr("0 x 0 px"));
    setWindowTitle(tr("Image Studio"));
    syncZoomControls();
}

void MainWindow::refreshDisplay()
{
    if (currentImage.isNull()) {
        showPlaceholder();
        return;
    }

    const QSize target(qMax(1, qRound(currentImage.width() * zoomFactor)),
                       qMax(1, qRound(currentImage.height() * zoomFactor)));

    const QImage shown = (target == currentImage.size())
                             ? currentImage
                             : currentImage.scaled(target, Qt::IgnoreAspectRatio,
                                                   Qt::SmoothTransformation);

    imageLabel->setText(QString());
    imageLabel->setPixmap(QPixmap::fromImage(shown));
    sizeLabel->setText(tr("%1 x %2 px").arg(currentImage.width()).arg(currentImage.height()));
}

void MainWindow::syncZoomControls()
{
    const int percent = qRound(zoomFactor * 100);
    {
        const QSignalBlocker blocker(zoomSlider);   // avoid slider -> setZoom loop
        zoomSlider->setValue(percent);
    }
    zoomLabel->setText(tr("%1%").arg(percent));
}

void MainWindow::updateActionStates()
{
    const bool hasImage = !currentImage.isNull();
    saveAsAct->setEnabled(hasImage);
    zoomInAct->setEnabled(hasImage);
    zoomOutAct->setEnabled(hasImage);
    actualSizeAct->setEnabled(hasImage);
    fitAct->setEnabled(hasImage);
    rotateLeftAct->setEnabled(hasImage);
    rotateRightAct->setEnabled(hasImage);
    rotateCustomAct->setEnabled(hasImage);
    restoreAct->setEnabled(hasImage);
    zoomSlider->setEnabled(hasImage);
}

// ---------------------------------------------------------------- zoom

void MainWindow::setZoom(double factor)
{
    if (currentImage.isNull()) {
        return;
    }

    factor = qBound(kMinZoom, factor, kMaxZoom);

    // Do not let the scaled image grow without limit
    const qint64 pixels = static_cast<qint64>(currentImage.width() * factor)
                          * static_cast<qint64>(currentImage.height() * factor);
    if (factor > zoomFactor && pixels > kMaxZoomPixels) {
        messageLabel->setText(tr("Zoom limit reached for this image size"));
        syncZoomControls();
        return;
    }

    zoomFactor = factor;
    refreshDisplay();
    syncZoomControls();
}

void MainWindow::onZoomIn()      { setZoom(zoomFactor * kZoomStep); }
void MainWindow::onZoomOut()     { setZoom(zoomFactor / kZoomStep); }
void MainWindow::onActualSize()  { setZoom(1.0); }

void MainWindow::onFitToWindow()
{
    if (currentImage.isNull()) {
        return;
    }
    const QSize view = scrollArea->viewport()->size() - QSize(4, 4);
    const double fx = static_cast<double>(view.width()) / currentImage.width();
    const double fy = static_cast<double>(view.height()) / currentImage.height();
    setZoom(qMin(fx, fy));
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == scrollArea->viewport() || watched == imageLabel)
        && event->type() == QEvent::Wheel) {
        auto *wheel = static_cast<QWheelEvent *>(event);
        if ((wheel->modifiers() & Qt::ControlModifier) && !currentImage.isNull()) {
            // 120 units = one notch = about +/- 13 %
            setZoom(zoomFactor * std::pow(1.001, wheel->angleDelta().y()));
            return true;        // consumed: do not scroll
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

// ---------------------------------------------------------------- rotate

void MainWindow::rotateImage(double angle)
{
    if (currentImage.isNull()) {
        return;
    }

    QTransform transform;
    transform.rotate(angle);
    const QImage rotated = currentImage.transformed(transform, Qt::SmoothTransformation);

    if (rotated.isNull()) {
        QMessageBox::warning(this, tr("Rotate Error"), tr("Failed to rotate the image."));
        return;
    }

    currentImage = rotated;
    refreshDisplay();
    messageLabel->setText(tr("Rotated %1 deg").arg(angle));
}

void MainWindow::onRotateLeft()  { rotateImage(-90.0); }
void MainWindow::onRotateRight() { rotateImage(90.0); }

void MainWindow::onRotateCustom()
{
    bool ok = false;
    const double angle = QInputDialog::getDouble(
        this, tr("Rotate by Angle"),
        tr("Angle in degrees (positive = clockwise):"),
        0.0, -360.0, 360.0, 1, &ok);

    if (!ok || qFuzzyIsNull(angle)) {
        return;     // cancelled or nothing to do
    }
    rotateImage(angle);
}

// ---------------------------------------------------------------- edit

void MainWindow::onRestoreOriginal()
{
    if (originalImage.isNull()) {
        return;
    }
    currentImage = originalImage;
    zoomFactor = 1.0;
    refreshDisplay();
    syncZoomControls();
    messageLabel->setText(tr("Restored original image"));
}

// ---------------------------------------------------------------- open

bool MainWindow::loadImageFile(const QString &path)
{
    // 1) file must exist and be readable
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile() || !info.isReadable()) {
        QMessageBox::warning(this, tr("Open Error"),
                             tr("The file does not exist or cannot be read:\n%1").arg(path));
        return false;
    }

    // 2) detect the real format from the file content (not just the extension)
    QImageReader reader(path);
    reader.setAutoTransform(true);          // respect EXIF orientation of JPG
    const QString format = QString::fromLatin1(reader.format()).toLower();

    if (format.isEmpty()) {
        QMessageBox::warning(this, tr("Open Error"),
                             tr("This file is not a valid image:\n%1").arg(info.fileName()));
        return false;
    }
    if (!kSupportedFormats.contains(format)) {
        QMessageBox::warning(this, tr("Open Error"),
                             tr("Unsupported format \"%1\".\nPlease choose a PNG, JPG or BMP file.")
                                 .arg(format.toUpper()));
        return false;
    }

    // 3) decode; the previous image stays untouched if this fails
    const QImage loaded = reader.read();
    if (loaded.isNull()) {
        QMessageBox::warning(this, tr("Open Error"),
                             tr("Failed to load image:\n%1").arg(reader.errorString()));
        return false;
    }

    originalImage = loaded;
    currentImage = loaded;
    currentFilePath = path;
    zoomFactor = 1.0;
    return true;
}

void MainWindow::onOpenImage()
{
    const QString fileName = QFileDialog::getOpenFileName(
        this,
        tr("Open Image"),
        lastDirectory,
        tr("Images (*.png *.jpg *.jpeg *.bmp);;All Files (*)"));

    // User pressed Cancel -> do nothing, keep current state
    if (fileName.isEmpty()) {
        messageLabel->setText(tr("Open cancelled"));
        return;
    }

    lastDirectory = QFileInfo(fileName).absolutePath();

    if (!loadImageFile(fileName)) {
        messageLabel->setText(tr("Failed to open: %1").arg(QFileInfo(fileName).fileName()));
        return;
    }

    refreshDisplay();
    syncZoomControls();
    updateActionStates();
    setWindowTitle(tr("Image Studio - %1").arg(QFileInfo(fileName).fileName()));
    messageLabel->setText(tr("Opened: %1").arg(fileName));
}

// ---------------------------------------------------------------- save as

void MainWindow::onSaveAs()
{
    if (currentImage.isNull()) {
        QMessageBox::information(this, tr("Save As"), tr("No image loaded to save."));
        return;
    }

    // Suggest "<original name>_edited.png" next to the original file
    const QFileInfo cur(currentFilePath);
    const QString suggested = cur.absolutePath() + "/" + cur.completeBaseName() + "_edited.png";

    QString selectedFilter;
    QString target = QFileDialog::getSaveFileName(
        this,
        tr("Save Image As"),
        suggested,
        tr("PNG Image (*.png);;JPEG Image (*.jpg *.jpeg);;BMP Image (*.bmp)"),
        &selectedFilter);

    if (target.isEmpty()) {
        messageLabel->setText(tr("Save cancelled"));
        return;
    }

    // If the typed name has no usable extension, take it from the chosen filter
    QString suffix = QFileInfo(target).suffix().toLower();
    if (!kSupportedFormats.contains(suffix)) {
        if (selectedFilter.contains("*.jpg")) {
            suffix = "jpg";
        } else if (selectedFilter.contains("*.bmp")) {
            suffix = "bmp";
        } else {
            suffix = "png";
        }
        target += "." + suffix;

        // The dialog could not warn about overwriting the corrected name
        if (QFileInfo::exists(target)) {
            const auto answer = QMessageBox::question(
                this, tr("Save Image As"),
                tr("%1 already exists.\nDo you want to replace it?").arg(QFileInfo(target).fileName()));
            if (answer != QMessageBox::Yes) {
                messageLabel->setText(tr("Save cancelled"));
                return;
            }
        }
    }

    // JPG / BMP have no (reliable) alpha: flatten onto white so that the corners
    // created by a free-angle rotation do not turn black.
    QImage output = currentImage;
    if (suffix != "png" && output.hasAlphaChannel()) {
        QImage flat(output.size(), QImage::Format_RGB32);
        flat.fill(Qt::white);
        QPainter painter(&flat);
        painter.drawImage(0, 0, output);
        painter.end();
        output = flat;
    }

    const int quality = (suffix == "jpg" || suffix == "jpeg") ? 95 : -1;
    if (!output.save(target, suffix.toLatin1().constData(), quality)) {
        QMessageBox::warning(this, tr("Save Error"),
                             tr("Failed to save image file:\n%1").arg(target));
        messageLabel->setText(tr("Save failed"));
        return;
    }

    currentFilePath = target;
    lastDirectory = QFileInfo(target).absolutePath();
    setWindowTitle(tr("Image Studio - %1").arg(QFileInfo(target).fileName()));
    messageLabel->setText(tr("Saved: %1").arg(target));
}
