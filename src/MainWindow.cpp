// ============================================================================
//  FLYINGWAVES TTS PRO
//  Flyandance JZ @ 2026
//  Copyright (C) 2026 Flyandance JZ
//  ----------------------------------------------------------------------------
//  This file is part of FlyingWaves TTS Pro.
//  Licensed under the GNU General Public License v3.0 or later.
//  SPDX-License-Identifier: GPL-3.0-or-later
//  Full license: licenses/GPL-3.0.txt
// ============================================================================

#include "MainWindow.h"
#include "AudioExporter.h"
#include "IpaConverter.h"
#include "MicrophoneRecorder.h"
#include "RuntimeLog.h"
#include "TtsSynthesis.h"
#include "WaveformWidget.h"

#include <QApplication>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDialog>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHash>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPixmap>
#include <QProgressBar>
#include <QPromise>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollBar>
#include <QResizeEvent>
#include <QSettings>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSizePolicy>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QThread>
#include <QToolButton>
#include <QTimer>
#include <QWheelEvent>
#include <QToolBar>
#include <QUrl>
#include <QUuid>
#include <QVariant>
#include <QVBoxLayout>
#include <QVector>
#include <QtConcurrent>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <kokoro.h>
#include <limits>
#include <functional>
#include <utility>

namespace {

class FlyingTabBar : public QTabBar {
public:
  explicit FlyingTabBar(QWidget *parent = nullptr) : QTabBar(parent) {
    setExpanding(false);
    setDrawBase(false);
    setUsesScrollButtons(false);
  }

  QSize tabSizeHint(int index) const override {
    Q_UNUSED(index);
    // 110 px visible tab plus 6 px inter-tab spacing, matching FlyingBytesPro.
    return QSize(116, 34);
  }

protected:
  void paintEvent(QPaintEvent *event) override {
    Q_UNUSED(event);

    static const QVector<QColor> selectedColors = {
        QColor("#FF9100"),
        QColor("#48AA62"),
        QColor("#469BD7"),
        QColor("#BEBEBE"),
        QColor("#C6A47E")};

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    constexpr qreal radius = 6.0;
    for (int i = 0; i < count(); ++i) {
      const QRectF r = tabRect(i).adjusted(0, 1, -6, 0);
      const bool selected = i == currentIndex();
      const QColor border = selected
          ? selectedColors.value(i, QColor("#8F9AA5"))
          : QColor("#B9C6D2");
      const QColor fill = selected ? QColor("#FFFFFF") : QColor("#E8EEF4");

      QPainterPath outer;
      outer.moveTo(r.left(), r.bottom() + 1.0);
      outer.lineTo(r.left(), r.top() + radius);
      outer.quadTo(r.left(), r.top(), r.left() + radius, r.top());
      outer.lineTo(r.right() - radius, r.top());
      outer.quadTo(r.right(), r.top(), r.right(), r.top() + radius);
      outer.lineTo(r.right(), r.bottom() + 1.0);
      outer.closeSubpath();

      if (selected) {
        // Paint the selected border as a filled ring instead of separate strokes.
        // This keeps both 6 px top corners continuous: 3 px top, 2 px sides,
        // and no colored bottom border.
        painter.fillPath(outer, border);

        const qreal side = 2.0;
        const qreal top = 3.0;
        const qreal innerRadius = 4.0;
        const QRectF innerRect(
            r.left() + side,
            r.top() + top,
            r.width() - side * 2.0,
            r.height() - top + 2.0);
        QPainterPath inner;
        inner.moveTo(innerRect.left(), innerRect.bottom() + 1.0);
        inner.lineTo(innerRect.left(), innerRect.top() + innerRadius);
        inner.quadTo(innerRect.left(), innerRect.top(),
                     innerRect.left() + innerRadius, innerRect.top());
        inner.lineTo(innerRect.right() - innerRadius, innerRect.top());
        inner.quadTo(innerRect.right(), innerRect.top(),
                     innerRect.right(), innerRect.top() + innerRadius);
        inner.lineTo(innerRect.right(), innerRect.bottom() + 1.0);
        inner.closeSubpath();
        painter.fillPath(inner, fill);
      } else {
        painter.fillPath(outer, fill);
        painter.setPen(QPen(border, 1.0));
        painter.drawPath(outer);
      }

      QFont font = painter.font();
      font.setBold(selected);
      painter.setFont(font);
      painter.setPen(QColor("#263746"));
      painter.drawText(r.adjusted(8, 2, -8, 0), Qt::AlignCenter, tabText(i));
    }
  }
};

class FlyingTabWidget : public QTabWidget {
public:
  explicit FlyingTabWidget(QWidget *parent = nullptr) : QTabWidget(parent) {
    setTabBar(new FlyingTabBar(this));
  }
};

class QueueListWidget : public QListWidget {
public:
  explicit QueueListWidget(QWidget *parent = nullptr) : QListWidget(parent) {}

  void setOrderChangedCallback(std::function<void()> callback) {
    orderChangedCallback_ = std::move(callback);
  }

  void setCardDragEnabled(bool enabled) {
    cardDragEnabled_ = enabled;
    if (!enabled) clearPendingMove();
  }

  bool cardDragEnabled() const {
    return cardDragEnabled_;
  }

  void queueMoveTaskOnto(quint64 sourceTaskId, quint64 targetTaskId) {
    if (!cardDragEnabled_ || sourceTaskId == 0 || targetTaskId == 0 ||
        sourceTaskId == targetTaskId) {
      clearPendingMove();
      return;
    }
    pendingSourceTaskId_ = sourceTaskId;
    pendingTargetTaskId_ = targetTaskId;
  }

  void commitQueuedMove(quint64 sourceTaskId) {
    if (!cardDragEnabled_ || pendingSourceTaskId_ == 0 ||
        pendingSourceTaskId_ != sourceTaskId || pendingTargetTaskId_ == 0) {
      clearPendingMove();
      return;
    }

    const quint64 targetTaskId = pendingTargetTaskId_;
    clearPendingMove();

    QVector<quint64> order;
    order.reserve(count());
    for (int i = 0; i < count(); ++i) {
      QListWidgetItem *candidate = item(i);
      if (candidate != nullptr) {
        order.push_back(candidate->data(Qt::UserRole).toULongLong());
      }
    }

    const int sourceRow = order.indexOf(sourceTaskId);
    const int targetRow = order.indexOf(targetTaskId);
    if (sourceRow < 0 || targetRow < 0 || sourceRow == targetRow) return;

    order.removeAt(sourceRow);
    order.insert(targetRow, sourceTaskId);

    // Keep every QListWidgetItem and QueueTaskBlock alive in its current row.
    // Only remap the task ID represented by each row. This avoids detaching or
    // reparenting the card that owns the active QDrag, which can invalidate the
    // source widget during Qt's drag/drop event processing.
    for (int rowIndex = 0; rowIndex < order.size() && rowIndex < count(); ++rowIndex) {
      if (QListWidgetItem *rowItem = item(rowIndex)) {
        rowItem->setData(Qt::UserRole,
                         QVariant::fromValue<qulonglong>(order.at(rowIndex)));
      }
    }

    if (orderChangedCallback_) orderChangedCallback_();
    relayoutCards();
  }

  void clearPendingMove() {
    pendingSourceTaskId_ = 0;
    pendingTargetTaskId_ = 0;
  }

  void relayoutCards() {
    if (relayoutInProgress_) return;
    relayoutInProgress_ = true;

    constexpr int gap = 8;
    constexpr int preferredCardWidth = 280;
    constexpr int minimumCardWidth = 240;
    constexpr int cardHeight = 82;

    auto chooseColumns = [&](int availableWidth) {
      int columns = std::clamp(
          (availableWidth + gap) / (preferredCardWidth + gap), 3, 6);
      while (columns > 3 &&
             (availableWidth - gap * (columns - 1)) / columns < minimumCardWidth) {
        --columns;
      }
      // Column count is determined only by available width, not by how many
      // tasks happen to be in the queue. This keeps every card the same width
      // when the final row is only partially filled.
      return columns;
    };

    const int scrollBarExtent =
        style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this);
    const int fullAvailable = std::max(
        1, viewport()->width() +
               (verticalScrollBar()->isVisible() ? scrollBarExtent : 0));

    int available = fullAvailable;
    int columns = chooseColumns(available);
    int rows = count() > 0 ? (count() + columns - 1) / columns : 0;
    int contentHeight = rows > 0 ? rows * cardHeight + (rows - 1) * gap : 0;

    // Reserve scrollbar width only when the rows actually overflow vertically.
    // If a scrollbar was visible for a larger queue and the queue later shrinks,
    // fullAvailable restores that width immediately instead of leaving a stale
    // narrower card layout behind.
    if (contentHeight > viewport()->height()) {
      available = std::max(1, fullAvailable - scrollBarExtent);
      columns = chooseColumns(available);
      rows = count() > 0 ? (count() + columns - 1) / columns : 0;
      contentHeight = rows > 0 ? rows * cardHeight + (rows - 1) * gap : 0;
    }

    const int cardWidth = std::max(
        minimumCardWidth,
        (available - gap * (std::max(1, columns) - 1)) / std::max(1, columns));

    for (int i = 0; i < count(); ++i) {
      if (QListWidgetItem *listItem = item(i)) {
        listItem->setSizeHint(QSize(cardWidth, cardHeight));
      }
    }

    // QListView is used only as the task/item owner. FlyingWaves owns the
    // visible geometry so the rules are deterministic: 3-6 columns, rows
    // always fill from the LEFT edge of the centered 80% Task box, and the
    // last partial row never recenters itself.
    doItemsLayout();
    for (int i = 0; i < count(); ++i) {
      const int row = i / columns;
      const int column = i % columns;
      const QModelIndex index = model()->index(i, 0);
      setPositionForIndex(
          QPoint(column * (cardWidth + gap), row * (cardHeight + gap)), index);
    }

    manualContentHeight_ = contentHeight;
    updateManualScrollRange();
    relayoutInProgress_ = false;
    viewport()->update();
  }

protected:
  void resizeEvent(QResizeEvent *event) override {
    QListWidget::resizeEvent(event);
    relayoutCards();
  }

  void updateGeometries() override {
    QListWidget::updateGeometries();
    updateManualScrollRange();
  }

private:
  void updateManualScrollRange() {
    if (scrollRangeUpdateInProgress_ || verticalScrollBar() == nullptr ||
        viewport() == nullptr) {
      return;
    }

    scrollRangeUpdateInProgress_ = true;
    const int page = std::max(1, viewport()->height());
    verticalScrollBar()->setPageStep(page);
    verticalScrollBar()->setSingleStep(24);
    verticalScrollBar()->setRange(0, std::max(0, manualContentHeight_ - page));
    scrollRangeUpdateInProgress_ = false;
  }

  std::function<void()> orderChangedCallback_;
  bool cardDragEnabled_ = true;
  bool relayoutInProgress_ = false;
  bool scrollRangeUpdateInProgress_ = false;
  int manualContentHeight_ = 0;
  quint64 pendingSourceTaskId_ = 0;
  quint64 pendingTargetTaskId_ = 0;
};

class QueueTaskBlock : public QFrame {
public:
  QueueTaskBlock(QueueListWidget *list,
                 QListWidgetItem *item,
                 std::function<void(quint64)> activateCallback,
                 QWidget *parent = nullptr)
      : QFrame(parent),
        list_(list),
        item_(item),
        activateCallback_(std::move(activateCallback)) {
    setAcceptDrops(true);
  }

protected:
  void mousePressEvent(QMouseEvent *event) override {
    if (event != nullptr && event->button() == Qt::LeftButton) {
      dragStart_ = event->position().toPoint();
    }
    QFrame::mousePressEvent(event);
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (event != nullptr &&
        event->buttons().testFlag(Qt::LeftButton) &&
        !dragStart_.isNull() &&
        (event->position().toPoint() - dragStart_).manhattanLength() >=
            QApplication::styleHints()->startDragDistance()) {
      dragStart_ = QPoint();
      if (list_ == nullptr || item_ == nullptr || !list_->cardDragEnabled()) return;

      auto *mime = new QMimeData();
      mime->setData(
          QStringLiteral("application/x-flyingwaves-queue-task"),
          QByteArray::number(item_->data(Qt::UserRole).toULongLong()));

      const quint64 sourceTaskId = item_->data(Qt::UserRole).toULongLong();
      list_->clearPendingMove();

      auto *drag = new QDrag(this);
      drag->setMimeData(mime);
      drag->setPixmap(grab());
      drag->setHotSpot(event->position().toPoint());
      drag->exec(Qt::MoveAction, Qt::MoveAction);

      // The target card only records the requested move. Apply it after
      // QDrag::exec() returns so the drag source card is no longer inside the
      // nested drag/drop operation.
      list_->commitQueuedMove(sourceTaskId);
      return;
    }
    QFrame::mouseMoveEvent(event);
  }

  void dragEnterEvent(QDragEnterEvent *event) override {
    if (event != nullptr && list_ != nullptr && list_->cardDragEnabled() &&
        event->mimeData()->hasFormat(
            QStringLiteral("application/x-flyingwaves-queue-task"))) {
      event->acceptProposedAction();
      return;
    }
    QFrame::dragEnterEvent(event);
  }

  void dropEvent(QDropEvent *event) override {
    if (event != nullptr && list_ != nullptr && item_ != nullptr &&
        list_->cardDragEnabled() &&
        event->mimeData()->hasFormat(
            QStringLiteral("application/x-flyingwaves-queue-task"))) {
      bool ok = false;
      const quint64 sourceTaskId = QString::fromLatin1(
          event->mimeData()->data(
              QStringLiteral("application/x-flyingwaves-queue-task")))
          .toULongLong(&ok);
      if (ok) {
        const quint64 targetTaskId = item_->data(Qt::UserRole).toULongLong();
        list_->queueMoveTaskOnto(sourceTaskId, targetTaskId);
        event->setDropAction(Qt::MoveAction);
        event->accept();
        return;
      }
    }
    QFrame::dropEvent(event);
  }

  void mouseDoubleClickEvent(QMouseEvent *event) override {
    if (event != nullptr && event->button() == Qt::LeftButton &&
        activateCallback_ && item_ != nullptr) {
      activateCallback_(item_->data(Qt::UserRole).toULongLong());
      event->accept();
      return;
    }
    QFrame::mouseDoubleClickEvent(event);
  }

private:
  QueueListWidget *list_ = nullptr;
  QListWidgetItem *item_ = nullptr;
  std::function<void(quint64)> activateCallback_;
  QPoint dragStart_;
};

void synthesize(QPromise<SynthesisResult> &promise,
                const SynthesisRequest &request) {
  promise.setProgressRange(0, 100);
  promise.setProgressValueAndText(0, "Starting isolated TTS worker");

  SynthesisResult result;
  if (request.cancelFlag &&
      request.cancelFlag->load(std::memory_order_relaxed)) {
    result.canceled = true;
    promise.addResult(result);
    return;
  }

  QTemporaryDir tempDir(
      QDir(QDir::tempPath()).filePath(QStringLiteral("FlyingWavesTTSPro_V3_2_15_XXXXXX")));
  if (!tempDir.isValid()) {
    result.message = "Could not create a temporary TTS worker directory.";
    RuntimeLog::write(result.message);
    promise.addResult(result);
    return;
  }

  const QString requestPath = tempDir.filePath("request.json");
  const QString resultPath = tempDir.filePath("result.json");
  const QString pcmPath = tempDir.filePath("audio.pcm16");
  QString ioError;
  if (!writeSynthesisRequestFile(requestPath, request, ioError)) {
    result.message = ioError;
    RuntimeLog::write(result.message);
    promise.addResult(result);
    return;
  }

  QProcess process;
  process.setProgram(QCoreApplication::applicationFilePath());
  process.setArguments({QStringLiteral("--tts-worker"),
                        requestPath,
                        resultPath,
                        pcmPath});
  process.setProcessChannelMode(QProcess::SeparateChannels);

  RuntimeLog::setStage("Launching isolated TTS worker process");
  RuntimeLog::write(QString("TTS worker executable: %1")
                        .arg(QCoreApplication::applicationFilePath()));
  RuntimeLog::write(QString("TTS worker input: %1 characters, %2 UTF-8 bytes")
                        .arg(request.text.size())
                        .arg(request.text.toUtf8().size()));
  process.start();
  if (!process.waitForStarted(10000)) {
    result.message = QString("Could not start isolated TTS worker: %1")
                         .arg(process.errorString());
    RuntimeLog::write(result.message);
    promise.addResult(result);
    return;
  }

  RuntimeLog::write(QString("TTS worker started: pid=%1")
                        .arg(process.processId()));
  promise.setProgressValueAndText(5, "Worker started");

  QByteArray stdoutBuffer;
  QStringList ordinaryStdoutLines;
  auto consumeWorkerStdout = [&]() {
    stdoutBuffer.append(process.readAllStandardOutput());
    while (true) {
      const qsizetype newline = stdoutBuffer.indexOf('\n');
      if (newline < 0) break;
      QByteArray line = stdoutBuffer.left(newline);
      stdoutBuffer.remove(0, newline + 1);
      if (line.endsWith('\r')) line.chop(1);
      if (line.startsWith("FWPROGRESS\t")) {
        const QList<QByteArray> fields = line.split('\t');
        if (fields.size() >= 3) {
          bool ok = false;
          const int value = fields.at(1).toInt(&ok);
          if (ok) {
            promise.setProgressValueAndText(
                std::clamp(value, 0, 100),
                QString::fromUtf8(fields.at(2)));
            continue;
          }
        }
      }
      if (!line.trimmed().isEmpty()) {
        ordinaryStdoutLines.append(QString::fromUtf8(line));
      }
    }
  };

  while (!process.waitForFinished(100)) {
    consumeWorkerStdout();
    if (request.cancelFlag &&
        request.cancelFlag->load(std::memory_order_relaxed)) {
      RuntimeLog::setStage("Stopping isolated TTS worker after cancel request");
      process.terminate();
      if (!process.waitForFinished(1500)) {
        process.kill();
        process.waitForFinished(3000);
      }
      result.canceled = true;
      RuntimeLog::write("TTS worker stopped after cancel request.");
      promise.addResult(result);
      return;
    }
  }

  consumeWorkerStdout();
  if (!stdoutBuffer.trimmed().isEmpty()) {
    QByteArray line = stdoutBuffer.trimmed();
    if (line.startsWith("FWPROGRESS\t")) {
      const QList<QByteArray> fields = line.split('\t');
      if (fields.size() >= 3) {
        bool ok = false;
        const int value = fields.at(1).toInt(&ok);
        if (ok) {
          promise.setProgressValueAndText(
              std::clamp(value, 0, 100),
              QString::fromUtf8(fields.at(2)));
        }
      }
    } else {
      ordinaryStdoutLines.append(QString::fromUtf8(line));
    }
  }

  const QString workerStdout = ordinaryStdoutLines.join('\n').trimmed();
  const QString workerStderr =
      QString::fromUtf8(process.readAllStandardError()).trimmed();
  if (!workerStdout.isEmpty()) {
    RuntimeLog::write(QString("TTS worker stdout: %1").arg(workerStdout));
  }
  if (!workerStderr.isEmpty()) {
    RuntimeLog::write(QString("TTS worker stderr: %1").arg(workerStderr));
  }

  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.message = QString(
        "The isolated TTS worker stopped unexpectedly (exit code %1). "
        "The main app remained open. Check LOG_RUNTIME.txt, "
        "LOG_NATIVE_STDERR.txt, and any CRASH_*.dmp file.")
                         .arg(process.exitCode());
    RuntimeLog::write(result.message);
    RuntimeLog::setStage("TTS worker failed without terminating GUI");
    promise.addResult(result);
    return;
  }

  if (!readSynthesisResultFiles(resultPath, pcmPath, result, ioError)) {
    result = {};
    result.message = ioError;
    RuntimeLog::write(result.message);
    promise.addResult(result);
    return;
  }

  RuntimeLog::write(QString("TTS worker completed: ok=%1 sampleRate=%2 pcmBytes=%3 backend=%4")
                        .arg(result.ok ? "true" : "false")
                        .arg(result.sampleRate)
                        .arg(result.pcm16.size())
                        .arg(result.backendName));
  RuntimeLog::setStage(result.ok ? "TTS worker result received"
                                 : "TTS worker returned an error");
  promise.addResult(result);
}

QGroupBox *makeToolbarBlock(const QString &title,
                            int width,
                            QWidget *parent) {
  auto *box = new QGroupBox(title, parent);
  box->setFixedSize(width, 108);
  box->setStyleSheet(
      "QGroupBox { border: 1px solid #AEBBC7; border-radius: 5px; "
      "margin-top: 9px; background: #F5F8FB; font-weight: 600; }"
      "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 3px; "
      "color: #30485D; }");
  return box;
}

constexpr int kSpeakVoicePathRole = Qt::UserRole;
constexpr int kSpeakVoiceIdRole = Qt::UserRole + 1;
constexpr int kSpeakEngineRole = Qt::UserRole + 2;
constexpr int kSpeakModelPathRole = Qt::UserRole + 3;
constexpr int kSpeakModelIdRole = Qt::UserRole + 4;
constexpr int kSpeakLanguageRole = Qt::UserRole + 5;
constexpr int kSpeakKeyRole = Qt::UserRole + 6;

struct SpeakBasicLesson {
  QString label;
  QString phrase;
  QString english;
};

QVector<SpeakBasicLesson> speakBasicLessonsFor(const QString &languageCode) {
  if (languageCode == QStringLiteral("zh")) {
    return {
        {QStringLiteral("Say Hello"), QStringLiteral("你好！"), QStringLiteral("Hello!")},
        {QStringLiteral("Good Morning"), QStringLiteral("早上好！"), QStringLiteral("Good morning!")},
        {QStringLiteral("How Are You"), QStringLiteral("你好吗？"), QStringLiteral("How are you?")},
        {QStringLiteral("Thank You"), QStringLiteral("谢谢。"), QStringLiteral("Thank you.")},
        {QStringLiteral("You're Welcome"), QStringLiteral("不客气。"), QStringLiteral("You're welcome.")},
        {QStringLiteral("Excuse Me"), QStringLiteral("不好意思。"), QStringLiteral("Excuse me.")},
        {QStringLiteral("Please Help Me"), QStringLiteral("请帮帮我。"), QStringLiteral("Please help me.")},
        {QStringLiteral("Find Bathroom"), QStringLiteral("洗手间在哪里？"), QStringLiteral("Where is the bathroom?")},
        {QStringLiteral("Ask The Price"), QStringLiteral("这个多少钱？"), QStringLiteral("How much is this?")},
        {QStringLiteral("Say Goodbye"), QStringLiteral("再见。"), QStringLiteral("Goodbye.")}};
  }

  if (languageCode == QStringLiteral("ja")) {
    return {
        {QStringLiteral("Say Hello"), QStringLiteral("こんにちは。"), QStringLiteral("Hello!")},
        {QStringLiteral("Good Morning"), QStringLiteral("おはようございます。"), QStringLiteral("Good morning!")},
        {QStringLiteral("How Are You"), QStringLiteral("お元気ですか。"), QStringLiteral("How are you?")},
        {QStringLiteral("Thank You"), QStringLiteral("ありがとうございます。"), QStringLiteral("Thank you.")},
        {QStringLiteral("You're Welcome"), QStringLiteral("どういたしまして。"), QStringLiteral("You're welcome.")},
        {QStringLiteral("Excuse Me"), QStringLiteral("すみません。"), QStringLiteral("Excuse me.")},
        {QStringLiteral("Please Help Me"), QStringLiteral("手伝ってください。"), QStringLiteral("Please help me.")},
        {QStringLiteral("Find Bathroom"), QStringLiteral("トイレはどこですか。"), QStringLiteral("Where is the bathroom?")},
        {QStringLiteral("Ask The Price"), QStringLiteral("これはいくらですか。"), QStringLiteral("How much is this?")},
        {QStringLiteral("Say Goodbye"), QStringLiteral("さようなら。"), QStringLiteral("Goodbye.")}};
  }

  if (languageCode == QStringLiteral("es")) {
    return {
        {QStringLiteral("Say Hello"), QStringLiteral("¡Hola!"), QStringLiteral("Hello!")},
        {QStringLiteral("Good Morning"), QStringLiteral("¡Buenos días!"), QStringLiteral("Good morning!")},
        {QStringLiteral("How Are You"), QStringLiteral("¿Cómo estás?"), QStringLiteral("How are you?")},
        {QStringLiteral("Thank You"), QStringLiteral("Gracias."), QStringLiteral("Thank you.")},
        {QStringLiteral("You're Welcome"), QStringLiteral("De nada."), QStringLiteral("You're welcome.")},
        {QStringLiteral("Excuse Me"), QStringLiteral("Disculpe."), QStringLiteral("Excuse me.")},
        {QStringLiteral("Please Help Me"), QStringLiteral("Por favor, ayúdeme."), QStringLiteral("Please help me.")},
        {QStringLiteral("Find Bathroom"), QStringLiteral("¿Dónde está el baño?"), QStringLiteral("Where is the bathroom?")},
        {QStringLiteral("Ask The Price"), QStringLiteral("¿Cuánto cuesta esto?"), QStringLiteral("How much is this?")},
        {QStringLiteral("Say Goodbye"), QStringLiteral("Adiós."), QStringLiteral("Goodbye.")}};
  }

  if (languageCode == QStringLiteral("vi_VN")) {
    return {
        {QStringLiteral("Say Hello"), QStringLiteral("Xin chào!"), QStringLiteral("Hello!")},
        {QStringLiteral("Good Morning"), QStringLiteral("Chào buổi sáng!"), QStringLiteral("Good morning!")},
        {QStringLiteral("How Are You"), QStringLiteral("Bạn khỏe không?"), QStringLiteral("How are you?")},
        {QStringLiteral("Thank You"), QStringLiteral("Cảm ơn bạn."), QStringLiteral("Thank you.")},
        {QStringLiteral("You're Welcome"), QStringLiteral("Không có gì."), QStringLiteral("You're welcome.")},
        {QStringLiteral("Excuse Me"), QStringLiteral("Xin lỗi."), QStringLiteral("Excuse me.")},
        {QStringLiteral("Please Help Me"), QStringLiteral("Làm ơn giúp tôi."), QStringLiteral("Please help me.")},
        {QStringLiteral("Find Bathroom"), QStringLiteral("Nhà vệ sinh ở đâu?"), QStringLiteral("Where is the bathroom?")},
        {QStringLiteral("Ask The Price"), QStringLiteral("Cái này bao nhiêu tiền?"), QStringLiteral("How much is this?")},
        {QStringLiteral("Say Goodbye"), QStringLiteral("Tạm biệt."), QStringLiteral("Goodbye.")}};
  }

  // General American and British RP use the same basic English phrases.
  return {
      {QStringLiteral("Say Hello"), QStringLiteral("Hello!"), QString()},
      {QStringLiteral("Good Morning"), QStringLiteral("Good morning!"), QString()},
      {QStringLiteral("How Are You"), QStringLiteral("How are you?"), QString()},
      {QStringLiteral("Thank You"), QStringLiteral("Thank you."), QString()},
      {QStringLiteral("You're Welcome"), QStringLiteral("You're welcome."), QString()},
      {QStringLiteral("Excuse Me"), QStringLiteral("Excuse me."), QString()},
      {QStringLiteral("Please Help Me"), QStringLiteral("Please help me."), QString()},
      {QStringLiteral("Find Bathroom"), QStringLiteral("Where is the bathroom?"), QString()},
      {QStringLiteral("Ask The Price"), QStringLiteral("How much is this?"), QString()},
      {QStringLiteral("Say Goodbye"), QStringLiteral("Goodbye."), QString()}};
}

QString currentSpeakTrainingText(const QTextEdit *edit) {
  if (edit == nullptr) return {};
  const QString lessonPhrase = edit->property("basicLessonPhrase").toString().trimmed();
  return lessonPhrase.isEmpty() ? edit->toPlainText().trimmed() : lessonPhrase;
}

QByteArray trimSpeechSilence(const QByteArray &pcm16, int sampleRate) {
  if (pcm16.isEmpty() || sampleRate <= 0 ||
      (pcm16.size() % static_cast<qsizetype>(sizeof(qint16))) != 0) {
    return pcm16;
  }

  const auto *samples = reinterpret_cast<const qint16 *>(pcm16.constData());
  const qsizetype sampleCount = pcm16.size() / static_cast<qsizetype>(sizeof(qint16));
  const int threshold = 260;
  qsizetype first = 0;
  while (first < sampleCount && std::abs(static_cast<int>(samples[first])) < threshold) ++first;
  if (first >= sampleCount) return pcm16;

  qsizetype last = sampleCount - 1;
  while (last > first && std::abs(static_cast<int>(samples[last])) < threshold) --last;

  const qsizetype margin = std::max<qsizetype>(1, sampleRate / 10);
  first = std::max<qsizetype>(0, first - margin);
  last = std::min<qsizetype>(sampleCount - 1, last + margin);
  return pcm16.mid(first * static_cast<qsizetype>(sizeof(qint16)),
                   (last - first + 1) * static_cast<qsizetype>(sizeof(qint16)));
}

QByteArray normalizedWaveformPcm(const QByteArray &pcm16) {
  if (pcm16.isEmpty() ||
      (pcm16.size() % static_cast<qsizetype>(sizeof(qint16))) != 0) {
    return pcm16;
  }
  const auto *samples = reinterpret_cast<const qint16 *>(pcm16.constData());
  const qsizetype sampleCount = pcm16.size() / static_cast<qsizetype>(sizeof(qint16));
  int peak = 0;
  for (qsizetype i = 0; i < sampleCount; ++i) {
    peak = std::max(peak, std::abs(static_cast<int>(samples[i])));
  }
  if (peak < 64) return pcm16;

  const double gain = std::min(8.0, 29490.0 / static_cast<double>(peak));
  QByteArray result = pcm16;
  auto *out = reinterpret_cast<qint16 *>(result.data());
  for (qsizetype i = 0; i < sampleCount; ++i) {
    const int value = static_cast<int>(std::lround(samples[i] * gain));
    out[i] = static_cast<qint16>(std::clamp(value, -32768, 32767));
  }
  return result;
}

struct PiperVoiceSpec {
  const char *id;
  const char *languageCode;
  const char *languageDisplay;
  const char *voiceDisplay;
};

const PiperVoiceSpec kPiperVoices[] = {
    {"vi_VN-vais1000-medium", "vi_VN", "Tiếng Việt (Vietnamese)", "🦋 VAIS1000 (Medium)"},
    {"ko_KR-kss-medium", "ko_KR", "한국어 (Korean)", "🦋 KSS (Medium)"},
    {"ur_PK-aegis_female-medium", "ur_PK", "اردو (Urdu)", "🦋 Aegis (Medium)"},
    {"ml_IN-meera-medium", "ml_IN", "മലയാളം (Malayalam)", "🦋 Meera (Medium)"},
    {"id_ID-news_tts-medium", "id_ID", "Bahasa (Indonesian)", "🦋 News TTS (Medium)"},
    {"ru_RU-irina-medium", "ru_RU", "Русский (Russian)", "🦋 Irina (Medium)"},
    {"uk_UA-tetiana-high", "uk_UA", "Українська (Ukrainian)", "🦋 Tetiana (High)"},
    {"fa_IR-gyro-medium", "fa_IR", "فارسی (Persian)", "🍀 Gyro (Medium)"},
    {"ar_JO-kareem-medium", "ar_JO", "العربية (Arabic)", "🍀 Kareem (Medium)"},
    {"ka_GE-natia-medium", "ka_GE", "ქართული (Georgian)", "🦋 Natia (Medium)"},
    {"pl_PL-gosia-medium", "pl_PL", "Polski (Polish)", "🦋 Gosia (Medium)"},
    {"sv_SE-alma-medium", "sv_SE", "Svenska (Swedish)", "🦋 Alma (Medium)"},
    {"bg_BG-dimitar-medium", "bg_BG", "Български (Bulgarian)", "🍀 Dimitar (Medium)"},
    {"de_DE-thorsten-high", "de_DE", "Deutsch (German)", "🍀 Thorsten (High)"},
    {"fr_FR-siwis-medium", "fr_FR", "Français (French)", "🦋 Siwis (Medium)"},
    {"te_IN-maya-medium", "te_IN", "తెలుగు (Telugu)", "🦋 Maya (Medium)"},
    {"hu_HU-anna-medium", "hu_HU", "Magyar (Hungarian)", "🦋 Anna (Medium)"}};

struct ZipVoiceProfile {
  QString id;
  QString name;
  QString languageCode;
  QString packagePath;
  QString audioPath;
  QString transcript;
};

constexpr int kZipVoiceProfileIdRole = Qt::UserRole + 1;
constexpr int kZipVoiceProfileAudioRole = Qt::UserRole + 2;
constexpr int kZipVoiceProfileTranscriptRole = Qt::UserRole + 3;
constexpr int kZipVoiceProfileLanguageRole = Qt::UserRole + 4;
constexpr auto kZipVoiceCustomId = "zipvoice-custom";
constexpr auto kZipVoicePackageType = "FlyingWavesZipVoiceProfile";

QString normalizeZipVoiceLanguageCode(const QString &code) {
  const QString normalized = code.trimmed().toLower();
  if (normalized == QStringLiteral("en-us") ||
      normalized == QStringLiteral("en-gb") ||
      normalized == QStringLiteral("zh")) {
    return normalized;
  }
  return QString();
}

QString zipVoiceLanguageDisplayName(const QString &code) {
  const QString normalized = normalizeZipVoiceLanguageCode(code);
  if (normalized == QStringLiteral("en-us")) return QStringLiteral("English US");
  if (normalized == QStringLiteral("en-gb")) return QStringLiteral("English UK");
  if (normalized == QStringLiteral("zh")) return QStringLiteral("Chinese");
  return QStringLiteral("Unknown");
}

QString inferLegacyZipVoiceLanguage(const QString &transcript) {
  for (const QChar ch : transcript) {
    const uint u = ch.unicode();
    if ((u >= 0x3400 && u <= 0x4DBF) ||
        (u >= 0x4E00 && u <= 0x9FFF) ||
        (u >= 0xF900 && u <= 0xFAFF)) {
      return QStringLiteral("zh");
    }
  }
  // Schema-1 profiles had no language metadata. English profiles default to US
  // until the user explicitly edits them in ZipVoice Manager.
  return QStringLiteral("en-us");
}

QString zipVoiceProfileStorageDirectory() {
  const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  return QDir(base).filePath("zipvoice/voices");
}

QString zipVoiceProfileCacheDirectory() {
  const QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  return QDir(base).filePath("zipvoice/voices");
}

bool writeZipVoiceProfilePackage(const QString &path,
                                 const QString &id,
                                 const QString &name,
                                 const QString &languageCode,
                                 const QString &transcript,
                                 const QByteArray &audio,
                                 QString *error = nullptr) {
  if (audio.isEmpty()) {
    if (error != nullptr) *error = QStringLiteral("Reference WAV is empty.");
    return false;
  }
  const QString normalizedLanguage = normalizeZipVoiceLanguageCode(languageCode);
  if (normalizedLanguage.isEmpty()) {
    if (error != nullptr) *error = QStringLiteral("Choose English US, English UK, or Chinese.");
    return false;
  }

  QJsonObject root;
  root.insert("type", QString::fromLatin1(kZipVoicePackageType));
  root.insert("schema", 2);
  root.insert("id", id);
  root.insert("name", name);
  root.insert("language", normalizedLanguage);
  root.insert("transcript", transcript);
  root.insert("audioSha256", QString::fromLatin1(
      QCryptographicHash::hash(audio, QCryptographicHash::Sha256).toHex()));
  root.insert("audioBase64", QString::fromLatin1(audio.toBase64()));

  QSaveFile output(path);
  if (!output.open(QIODevice::WriteOnly)) {
    if (error != nullptr) *error = QStringLiteral("Could not create the voice-profile package.");
    return false;
  }
  const QByteArray document = QJsonDocument(root).toJson(QJsonDocument::Compact);
  if (output.write(document) != document.size() || !output.commit()) {
    if (error != nullptr) *error = QStringLiteral("Could not save the voice-profile package.");
    return false;
  }
  return true;
}

bool readZipVoiceProfilePackage(const QString &packagePath,
                                ZipVoiceProfile &profile,
                                QString *error = nullptr) {
  QFile input(packagePath);
  if (!input.open(QIODevice::ReadOnly)) {
    if (error != nullptr) *error = QStringLiteral("Could not open the voice-profile package.");
    return false;
  }
  QJsonParseError parseError;
  const QJsonDocument document = QJsonDocument::fromJson(input.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    if (error != nullptr) *error = QStringLiteral("Voice-profile package is not valid JSON.");
    return false;
  }
  const QJsonObject root = document.object();
  const int schema = root.value("schema").toInt();
  if (root.value("type").toString() != QString::fromLatin1(kZipVoicePackageType) ||
      (schema != 1 && schema != 2)) {
    if (error != nullptr) *error = QStringLiteral("Unsupported voice-profile package format.");
    return false;
  }

  const QString id = root.value("id").toString().trimmed();
  const QString name = root.value("name").toString().trimmed();
  const QString transcript = root.value("transcript").toString();
  const QString languageCode = schema >= 2
      ? normalizeZipVoiceLanguageCode(root.value("language").toString())
      : inferLegacyZipVoiceLanguage(transcript);
  const QByteArray audio = QByteArray::fromBase64(
      root.value("audioBase64").toString().toLatin1());
  if (id.isEmpty() || name.isEmpty() || languageCode.isEmpty() ||
      transcript.trimmed().isEmpty() || audio.isEmpty()) {
    if (error != nullptr) *error = QStringLiteral("Voice-profile package is incomplete.");
    return false;
  }

  const QByteArray actualHash =
      QCryptographicHash::hash(audio, QCryptographicHash::Sha256).toHex();
  const QByteArray storedHash = root.value("audioSha256").toString().toLatin1();
  if (!storedHash.isEmpty() && storedHash != actualHash) {
    if (error != nullptr) *error = QStringLiteral("Voice-profile audio checksum does not match.");
    return false;
  }

  const QString cacheDir = zipVoiceProfileCacheDirectory();
  if (!QDir().mkpath(cacheDir)) {
    if (error != nullptr) *error = QStringLiteral("Could not create the private voice-profile cache.");
    return false;
  }
  const QString audioPath = QDir(cacheDir).filePath(
      id + "_" + QString::fromLatin1(actualHash.left(16)) + ".wav");
  if (!QFileInfo::exists(audioPath)) {
    QSaveFile wav(audioPath);
    if (!wav.open(QIODevice::WriteOnly) || wav.write(audio) != audio.size() || !wav.commit()) {
      if (error != nullptr) *error = QStringLiteral("Could not materialize the private reference WAV.");
      return false;
    }
  }

  profile.id = id;
  profile.name = name;
  profile.languageCode = languageCode;
  profile.packagePath = QDir::cleanPath(packagePath);
  profile.audioPath = QDir::cleanPath(audioPath);
  profile.transcript = transcript;
  return true;
}

void saveZipVoiceProfiles(const QVector<ZipVoiceProfile> &profiles) {
  QSettings settings;
  settings.remove("zipvoice/profiles");
  settings.beginWriteArray("zipvoice/profiles", profiles.size());
  for (int i = 0; i < profiles.size(); ++i) {
    settings.setArrayIndex(i);
    const ZipVoiceProfile &profile = profiles.at(i);
    settings.setValue("id", profile.id);
    settings.setValue("name", profile.name);
    settings.setValue("packagePath", profile.packagePath);
  }
  settings.endArray();
  settings.sync();
}

QVector<ZipVoiceProfile> loadZipVoiceProfiles() {
  QVector<ZipVoiceProfile> profiles;
  struct LegacyProfile {
    QString id;
    QString name;
    QString audioPath;
    QString transcript;
  };
  QVector<LegacyProfile> legacy;
  bool rewriteIndex = false;

  QSettings settings;
  const int count = settings.beginReadArray("zipvoice/profiles");
  profiles.reserve(count);
  legacy.reserve(count);
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    const QString id = settings.value("id").toString().trimmed();
    const QString name = settings.value("name").toString().trimmed();
    const QString packagePath = settings.value("packagePath").toString().trimmed();
    if (!packagePath.isEmpty()) {
      ZipVoiceProfile profile;
      if (readZipVoiceProfilePackage(packagePath, profile) &&
          profile.id == id && !profile.name.isEmpty()) {
        profiles.push_back(profile);
      }
      continue;
    }

    LegacyProfile old;
    old.id = id;
    old.name = name;
    old.audioPath = settings.value("audioPath").toString().trimmed();
    old.transcript = settings.value("transcript").toString();
    if (!old.id.isEmpty() && !old.name.isEmpty() && !old.audioPath.isEmpty() &&
        !old.transcript.trimmed().isEmpty()) {
      legacy.push_back(old);
      rewriteIndex = true;
    }
  }
  settings.endArray();

  if (!legacy.isEmpty()) {
    const QString storageDir = zipVoiceProfileStorageDirectory();
    if (QDir().mkpath(storageDir)) {
      for (const LegacyProfile &old : std::as_const(legacy)) {
        QFile input(old.audioPath);
        if (!input.open(QIODevice::ReadOnly)) continue;
        const QByteArray audio = input.readAll();
        if (audio.isEmpty()) continue;
        const QString packagePath = QDir(storageDir).filePath(old.id + ".fwvoice");
        const QString languageCode = inferLegacyZipVoiceLanguage(old.transcript);
        if (!writeZipVoiceProfilePackage(packagePath, old.id, old.name,
                                         languageCode, old.transcript, audio)) {
          continue;
        }
        ZipVoiceProfile migrated;
        if (readZipVoiceProfilePackage(packagePath, migrated)) {
          profiles.push_back(migrated);
        }
      }
    }
  }

  if (rewriteIndex) saveZipVoiceProfiles(profiles);
  return profiles;
}

int zipVoiceProfileIndexById(const QVector<ZipVoiceProfile> &profiles,
                             const QString &id) {
  for (int i = 0; i < profiles.size(); ++i) {
    if (profiles.at(i).id == id) return i;
  }
  return -1;
}

QString actionButtonStyle(const QString &color,
                          const QString &border,
                          const QString &hoverBackground,
                          const QString &hoverBorder,
                          const QString &pressedBackground) {
  return QString(
      "QPushButton { color: %1; background: #FFFFFF; border: 1px solid %2; "
      "border-radius: 5px; padding: 4px 12px; min-height: 26px; font-weight: 600; }"
      "QPushButton:hover { background: %3; border-color: %4; }"
      "QPushButton:pressed { background: %5; }"
      "QPushButton:disabled { color: #9AA3AB; background: #F2F4F5; border-color: #CDD3D8; }")
      .arg(color, border, hoverBackground, hoverBorder, pressedBackground);
}

QString blueActionButtonStyle() {
  return actionButtonStyle("#2563B2", "#9DB9D5", "#F1F7FD", "#6F9BC5", "#E5F0FA");
}

QString greenActionButtonStyle() {
  return actionButtonStyle("#2F8B53", "#91C6A4", "#F1FAF4", "#62AA7A", "#E3F4E9");
}

QString purpleActionButtonStyle() {
  return actionButtonStyle("#7456B3", "#B8A8D6", "#F7F4FC", "#8967CA", "#EEE8F8");
}

QString orangeActionButtonStyle() {
  return actionButtonStyle("#C8672F", "#E6B28F", "#FFF7F2", "#D98755", "#FCEBDD");
}

QString redActionButtonStyle() {
  return actionButtonStyle("#A43C3C", "#D8A0A0", "#FDF3F3", "#C96C6C", "#F7E2E2");
}

}  // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
  setWindowTitle("FlyingWaves TTS Pro V3.2.20");
  resize(1280, 780);

  const QString iconPath = QDir(findResourcesDirectory()).filePath("ui/FD-Icon.png");
  if (QFileInfo::exists(iconPath)) {
    setWindowIcon(QIcon(iconPath));
  }

  // -----------------------------------------------------------------------
  // Fixed top toolbar: AI Speech, TTS Engine, Language, Voice/Speed, Convert, Queue.
  // -----------------------------------------------------------------------
  auto *toolbar = new QToolBar("Main Toolbar", this);
  toolbar->setObjectName("mainToolbar");
  toolbar->setMovable(false);
  toolbar->setFloatable(false);
  toolbar->setAllowedAreas(Qt::TopToolBarArea);
  toolbar->setFixedHeight(120);
  toolbar->setStyleSheet(
      "QToolBar#mainToolbar { background: #E9F0F6; border: 0; "
      "border-bottom: 1px solid #A9B8C6; spacing: 7px; padding: 2px 8px; }"
      "QToolBar#mainToolbar QComboBox { min-height: 24px; padding: 1px 6px; }"
      "QToolBar#mainToolbar QPushButton { min-height: 24px; }");

  auto *aiVoiceBox = makeToolbarBlock("AI Speech", 98, toolbar);
  auto *aiVoiceImage = new QLabel(aiVoiceBox);
  aiVoiceImage->setFixedSize(85, 82);
  aiVoiceImage->setGeometry(6, 20, 85, 82);
  aiVoiceImage->setAlignment(Qt::AlignCenter);
  const QString aiVoiceImagePath =
      QDir(findResourcesDirectory()).filePath("ui/Voice_engine.png");
  if (QFileInfo::exists(aiVoiceImagePath)) {
    const QPixmap pixmap(aiVoiceImagePath);
    aiVoiceImage->setPixmap(pixmap.scaled(
        aiVoiceImage->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
  }
  toolbar->addWidget(aiVoiceBox);

  auto *engineBox = makeToolbarBlock("TTS Engine", 200, toolbar);
  auto *engineLayout = new QGridLayout(engineBox);
  engineLayout->setContentsMargins(8, 14, 8, 7);
  engineLayout->setHorizontalSpacing(7);
  engineLayout->setVerticalSpacing(7);
  engineLayout->setAlignment(Qt::AlignTop);
  modelCombo = new QComboBox(engineBox);
  modelCombo->setFixedHeight(27);
  backendCombo = new QComboBox(engineBox);
  backendCombo->addItem("CPU", static_cast<int>(KOKORO_BACKEND_CPU));
  backendCombo->addItem("GPU (Vulkan)", static_cast<int>(KOKORO_BACKEND_VULKAN));
  auto *modelLabel = new QLabel("Model", engineBox);
  auto *backendLabel = new QLabel("Hardware", engineBox);
  modelLabel->setFixedWidth(48);
  backendLabel->setFixedWidth(58);
  engineLayout->addWidget(modelLabel, 0, 0);
  engineLayout->addWidget(modelCombo, 0, 1, 1, 1, Qt::AlignTop);
  engineLayout->addWidget(backendLabel, 1, 0);
  engineLayout->addWidget(backendCombo, 1, 1);
  engineLayout->setColumnStretch(1, 1);
  toolbar->addWidget(engineBox);

  auto *languageBox = makeToolbarBlock("Language", 185, toolbar);
  auto *languageLayout = new QVBoxLayout(languageBox);
  languageLayout->setContentsMargins(8, 14, 8, 7);
  languageLayout->setSpacing(7);
  languageLayout->setAlignment(Qt::AlignTop);
  languageCombo = new QComboBox(languageBox);
  languageCombo->setFixedHeight(27);
  languageCombo->setMaxVisibleItems(20);
  languageCombo->view()->setMinimumWidth(230);
  languageCombo->addItem("English (US)", "en-us");
  languageCombo->addItem("English (UK)", "en-gb");
  languageCombo->addItem("中文 (Chinese)", "zh");
  languageCombo->addItem("日本語 (Japanese)", "ja");
  languageCombo->addItem("हिन्दी (Hindi)", "hi");
  languageCombo->addItem("Español (Spanish)", "es");
  languageCombo->addItem("Português (Portuguese)", "pt-br");
  languageCombo->addItem("Italiano (Italian)", "it");
  languageCombo->addItem("Français (French)", "fr-fr");
  languageCountLabel = new QLabel(languageBox);
  languageCountLabel->setAlignment(Qt::AlignCenter);
  languageCountLabel->setStyleSheet(
      "color: #526779; font-size: 12px; font-weight: 600;");
  languageCountLabel->setText(QString("%1 Languages: 0/0 Voices")
                                  .arg(languageCombo->count()));
  languageLayout->addWidget(languageCombo, 0, Qt::AlignTop);
  languageLayout->addWidget(languageCountLabel);
  toolbar->addWidget(languageBox);

  auto *voiceBox = makeToolbarBlock("Voice", 280, toolbar);
  auto *voiceLayout = new QVBoxLayout(voiceBox);
  voiceLayout->setContentsMargins(8, 14, 8, 7);
  voiceLayout->setSpacing(6);
  voiceLayout->setAlignment(Qt::AlignTop);
  voiceCombo = new QComboBox(voiceBox);
  voiceCombo->setFixedHeight(27);
  voiceCombo->setMaxVisibleItems(30);
  voiceCombo->view()->setMinimumWidth(330);
  voiceLayout->addWidget(voiceCombo, 0, Qt::AlignTop);

  auto *speedRow = new QHBoxLayout();
  speedRow->setContentsMargins(0, 0, 0, 0);
  speedRow->setSpacing(5);
  auto *speedLabel = new QLabel("Speed", voiceBox);
  speedLabel->setFixedWidth(34);
  speedSlider = new QSlider(Qt::Horizontal, voiceBox);
  speedSlider->setRange(25, 400);
  speedSlider->setValue(100);
  speedSlider->setSingleStep(1);
  speedSlider->setPageStep(10);
  speedSlider->setStyleSheet(
      "QSlider::groove:horizontal { height: 4px; background: #C8D2DB; border-radius: 2px; }"
      "QSlider::sub-page:horizontal { background: #4C91C4; border-radius: 2px; }"
      "QSlider::add-page:horizontal { background: #C8D2DB; border-radius: 2px; }"
      "QSlider::handle:horizontal { background: #2F7FB8; border: 1px solid #175C88; "
      "width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; }");
  speedSpinBox = new QDoubleSpinBox(voiceBox);
  speedSpinBox->setRange(0.25, 4.00);
  speedSpinBox->setDecimals(2);
  speedSpinBox->setSingleStep(0.05);
  speedSpinBox->setValue(1.00);
  speedSpinBox->setSuffix("x");
  speedSpinBox->setKeyboardTracking(false);
  speedSpinBox->setButtonSymbols(QAbstractSpinBox::NoButtons);
  speedSpinBox->setAlignment(Qt::AlignCenter);
  speedSpinBox->setFixedSize(68, 26);
  speedSpinBox->setStyleSheet(
      "QDoubleSpinBox { background: #FFFFFF; border: 1px solid #CBD4DC; "
      "border-right: 0; border-top-left-radius: 4px; border-bottom-left-radius: 4px; "
      "border-top-right-radius: 0; border-bottom-right-radius: 0; padding: 1px 4px; }");
  speedDefaultButton = new QPushButton(voiceBox);
  speedDefaultButton->setFixedSize(28, 26);
  speedDefaultButton->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
  speedDefaultButton->setIconSize(QSize(15, 15));
  speedDefaultButton->setToolTip("Reset speed to 1.00x");
  speedDefaultButton->setStyleSheet(
      "QPushButton { background: #FFFFFF; border: 1px solid #CBD4DC; "
      "border-top-left-radius: 0; border-bottom-left-radius: 0; "
      "border-top-right-radius: 4px; border-bottom-right-radius: 4px; padding: 0; }"
      "QPushButton:hover { background: #F3F7FA; }");
  auto *speedEditGroup = new QHBoxLayout();
  speedEditGroup->setContentsMargins(0, 0, 0, 0);
  speedEditGroup->setSpacing(0);
  speedEditGroup->addWidget(speedSpinBox);
  speedEditGroup->addWidget(speedDefaultButton);
  speedRow->addWidget(speedLabel);
  speedRow->addWidget(speedSlider, 1);
  speedRow->addLayout(speedEditGroup);
  voiceLayout->addLayout(speedRow);
  toolbar->addWidget(voiceBox);

  auto *convertBox = makeToolbarBlock("Convert", 98, toolbar);
  convertButton = new QToolButton(convertBox);
  convertButton->setObjectName("convertButton");
  convertButton->setFixedSize(85, 85);
  convertButton->setGeometry(6, 19, 85, 85);
  convertButton->setIconSize(QSize(76, 78));
  convertButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
  convertButton->setAutoRaise(false);
  convertButton->setFocusPolicy(Qt::NoFocus);
  convertButton->setCursor(Qt::PointingHandCursor);
  // Match FlyingBytesPro's simple toolbar image-button behavior: the state
  // background is painted behind the icon. Never tint/paint over Start_Button.png.
  convertButton->setStyleSheet(QStringLiteral(
      "QToolButton { border: none; border-radius: 8px; background: transparent; padding: 0px; }"
      "QToolButton:hover { border: none; background: rgba(43, 125, 183, 24); }"
      "QToolButton:pressed { border: none; background: rgba(43, 125, 183, 48); padding-left: 2px; padding-top: 2px; }"
      "QToolButton:disabled { border: none; background: transparent; }"));
  const QString startButtonPath = QDir(findResourcesDirectory()).filePath("ui/Start_Button.png");
  if (QFileInfo::exists(startButtonPath)) {
    convertButton->setIcon(QIcon(startButtonPath));
  }
  convertButton->setToolTip("Convert text to speech");
  toolbar->addWidget(convertBox);

  auto *queueBox = makeToolbarBlock("Queue", 98, toolbar);
  queueButton = new QToolButton(queueBox);
  queueButton->setObjectName("queueButton");
  queueButton->setFixedSize(85, 85);
  queueButton->setGeometry(6, 19, 85, 85);
  queueButton->setIconSize(QSize(76, 78));
  queueButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
  queueButton->setAutoRaise(false);
  queueButton->setFocusPolicy(Qt::NoFocus);
  queueButton->setCursor(Qt::PointingHandCursor);
  queueButton->setStyleSheet(QStringLiteral(
      "QToolButton { border: none; border-radius: 8px; background: transparent; padding: 0px; }"
      "QToolButton:hover { border: none; background: rgba(43, 125, 183, 24); }"
      "QToolButton:pressed { border: none; background: rgba(43, 125, 183, 48); padding-left: 2px; padding-top: 2px; }"
      "QToolButton:disabled { border: none; background: transparent; }"));
  const QString queueButtonPath =
      QDir(findResourcesDirectory()).filePath("ui/Que_Add_Button.png");
  if (QFileInfo::exists(queueButtonPath)) {
    queueButton->setIcon(QIcon(queueButtonPath));
  }
  queueButton->setToolTip("Add current TTS task to the queue");
  toolbar->addWidget(queueBox);

  auto *toolbarSpacer = new QWidget(toolbar);
  toolbarSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  toolbar->addWidget(toolbarSpacer);
  addToolBar(Qt::TopToolBarArea, toolbar);

  // With Project and Files removed, the remaining fixed toolbar fits at this
  // width without collapsing actions into the overflow chevron.
  setMinimumSize(1040, 650);

  // -----------------------------------------------------------------------
  // Middle tabs and main workspace.
  // -----------------------------------------------------------------------
  auto *central = new QWidget(this);
  auto *rootLayout = new QVBoxLayout(central);
  rootLayout->setContentsMargins(8, 7, 8, 8);
  rootLayout->setSpacing(0);

  tabs = new FlyingTabWidget(central);
  tabs->setObjectName("mainTabs");
  tabs->setStyleSheet(
      "QTabWidget#mainTabs::pane { border: 1px solid #B9C6D2; top: -1px; "
      "background: white; }"
      "QTabWidget#mainTabs::tab-bar { left: 16px; }");

  // -----------------------------------------------------------------------
  // TTS tab.
  // -----------------------------------------------------------------------
  auto *ttsTab = new QWidget(tabs);
  ttsTab->setObjectName("ttsPage");
  ttsTab->setStyleSheet("QWidget#ttsPage { background: #FBFCFD; }");
  auto *ttsLayout = new QVBoxLayout(ttsTab);
  ttsLayout->setContentsMargins(12, 12, 12, 12);
  ttsLayout->setSpacing(8);

  textEdit = new QTextEdit(ttsTab);
  textEdit->setPlaceholderText("Enter or paste text to convert to speech...");
  textEdit->setAcceptRichText(false);
  textEdit->installEventFilter(this);

  zipVoiceReferenceBox = new QGroupBox(ttsTab);
  auto *zipVoiceOuterLayout = new QHBoxLayout(zipVoiceReferenceBox);
  zipVoiceOuterLayout->setContentsMargins(10, 14, 10, 8);
  zipVoiceOuterLayout->setSpacing(9);

  auto *zipVoiceProfilesBox = new QGroupBox("ZipVoice Manager", zipVoiceReferenceBox);
  zipVoiceProfilesBox->setFixedWidth(126);
  auto *zipProfilesLayout = new QVBoxLayout(zipVoiceProfilesBox);
  zipProfilesLayout->setContentsMargins(7, 12, 7, 7);
  zipProfilesLayout->setAlignment(Qt::AlignCenter);
  zipVoiceProfileManagerButton = new QToolButton(zipVoiceProfilesBox);
  zipVoiceProfileManagerButton->setFixedSize(74, 74);
  zipVoiceProfileManagerButton->setIconSize(QSize(64, 64));
  zipVoiceProfileManagerButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
  zipVoiceProfileManagerButton->setAutoRaise(false);
  zipVoiceProfileManagerButton->setCursor(Qt::PointingHandCursor);
  zipVoiceProfileManagerButton->setToolTip("Create and manage reusable ZipVoice voice profiles");
  zipVoiceProfileManagerButton->setStyleSheet(QStringLiteral(
      "QToolButton { border: none; border-radius: 7px; background: transparent; padding: 1px; color: #30485D; }"
      "QToolButton:hover { background: rgba(43, 125, 183, 24); }"
      "QToolButton:pressed { background: rgba(43, 125, 183, 48); padding-left: 2px; padding-top: 2px; }"
      "QToolButton:disabled { color: #9AA3AB; background: transparent; }"));
  const QString customVoiceButtonPath =
      QDir(findResourcesDirectory()).filePath("ui/custom_voice_button.png");
  if (QFileInfo::exists(customVoiceButtonPath)) {
    zipVoiceProfileManagerButton->setIcon(QIcon(customVoiceButtonPath));
  }
  zipProfilesLayout->addWidget(zipVoiceProfileManagerButton, 0, Qt::AlignCenter);

  auto *zipVoiceCustomBox = new QGroupBox("Custom ZipVoice", zipVoiceReferenceBox);
  auto *zipReferenceLayout = new QGridLayout(zipVoiceCustomBox);
  zipReferenceLayout->setContentsMargins(10, 12, 10, 7);
  zipReferenceLayout->setHorizontalSpacing(7);
  zipReferenceLayout->setVerticalSpacing(5);
  zipVoiceReferenceAudioEdit = new QLineEdit(zipVoiceCustomBox);
  zipVoiceReferenceAudioEdit->setReadOnly(false);
  zipVoiceReferenceAudioEdit->setPlaceholderText("Load a short external reference WAV for Custom Voice");
  zipVoiceReferenceBrowseButton = new QPushButton("  Browse...", zipVoiceCustomBox);
  zipVoiceReferenceBrowseButton->setFixedWidth(112);
  zipVoiceReferenceBrowseButton->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
  zipVoiceReferenceBrowseButton->setStyleSheet(blueActionButtonStyle());
  zipVoiceReferenceBrowseButton->setCursor(Qt::PointingHandCursor);
  zipVoiceReferenceTextEdit = new QLineEdit(zipVoiceCustomBox);
  zipVoiceReferenceTextEdit->setPlaceholderText("Exact transcript of the external reference WAV");
  zipReferenceLayout->addWidget(new QLabel("Reference WAV", zipVoiceCustomBox), 0, 0);
  zipReferenceLayout->addWidget(zipVoiceReferenceAudioEdit, 0, 1);
  zipReferenceLayout->addWidget(zipVoiceReferenceBrowseButton, 0, 2);
  zipReferenceLayout->addWidget(new QLabel("Transcript", zipVoiceCustomBox), 1, 0);
  zipReferenceLayout->addWidget(zipVoiceReferenceTextEdit, 1, 1, 1, 2);
  zipReferenceLayout->setColumnStretch(1, 1);

  zipVoiceOuterLayout->addWidget(zipVoiceProfilesBox, 0);
  zipVoiceOuterLayout->addWidget(zipVoiceCustomBox, 1);
  zipVoiceReferenceBox->setVisible(false);

  generationProgress = new QProgressBar(ttsTab);
  generationProgress->setRange(0, 100);
  generationProgress->setValue(0);
  generationProgress->setTextVisible(true);
  generationProgress->setFormat("%p%");
  generationProgress->setFixedHeight(16);
  generationProgress->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  statusLabel = new QLabel(this);
  statusLabel->setFixedSize(0, 0);
  statusLabel->hide();

  auto *audioStrip = new QFrame(ttsTab);
  audioStrip->setObjectName("audioStrip");
  audioStrip->setFixedHeight(108);
  audioStrip->setStyleSheet(
      "QFrame#audioStrip { background: #F5F8FA; border: 1px solid #B8C4CF; "
      "border-radius: 5px; }");
  auto *audioStripLayout = new QHBoxLayout(audioStrip);
  audioStripLayout->setContentsMargins(7, 7, 7, 7);
  audioStripLayout->setSpacing(7);

  auto *statsBox = new QGroupBox("Statistics", audioStrip);
  statsBox->setFixedWidth(175);
  auto *statsLayout = new QVBoxLayout(statsBox);
  statsLayout->setContentsMargins(10, 14, 10, 8);
  wordCountLabel = new QLabel("Words: 0", statsBox);
  audioDurationLabel = new QLabel("Audio: --", statsBox);
  conversionTimeLabel = new QLabel("Conversion: --", statsBox);
  statsLayout->addWidget(wordCountLabel);
  statsLayout->addWidget(audioDurationLabel);
  statsLayout->addWidget(conversionTimeLabel);
  statsLayout->addStretch(1);

  auto *waveBox = new QGroupBox("Converted Voice Waveform", audioStrip);
  auto *waveLayout = new QVBoxLayout(waveBox);
  waveLayout->setContentsMargins(8, 13, 8, 6);
  waveformWidget = new WaveformWidget(waveBox);
  waveLayout->addWidget(waveformWidget, 1);

  auto *playBox = new QGroupBox("Audio", audioStrip);
  playBox->setFixedWidth(188);
  auto *playLayout = new QHBoxLayout(playBox);
  playLayout->setContentsMargins(10, 18, 10, 8);
  playPauseButton = new QPushButton(playBox);
  stopButton = new QPushButton(playBox);
  saveButton = new QPushButton(playBox);
  playPauseButton->setFixedSize(48, 48);
  stopButton->setFixedSize(48, 48);
  saveButton->setFixedSize(48, 48);
  playPauseButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
  stopButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
  saveButton->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
  playPauseButton->setIconSize(QSize(27, 27));
  stopButton->setIconSize(QSize(27, 27));
  saveButton->setIconSize(QSize(27, 27));
  playPauseButton->setToolTip("Play / Pause");
  stopButton->setToolTip("Stop");
  saveButton->setToolTip("Save Audio");
  playLayout->addWidget(playPauseButton);
  playLayout->addWidget(stopButton);
  playLayout->addWidget(saveButton);

  audioStripLayout->addWidget(statsBox);
  audioStripLayout->addWidget(waveBox, 1);
  audioStripLayout->addWidget(playBox);

  ttsLayout->addWidget(textEdit, 1);
  ttsLayout->addWidget(zipVoiceReferenceBox);
  ttsLayout->addWidget(generationProgress);
  ttsLayout->addWidget(audioStrip);

  // -----------------------------------------------------------------------
  // Task tab. Queued TTS jobs keep a snapshot of their own voice/settings,
  // process sequentially, and save automatically to the configured folder.
  // -----------------------------------------------------------------------
  auto *taskTab = new QWidget(tabs);
  taskTab->setObjectName("taskPage");
  taskTab->setStyleSheet("QWidget#taskPage { background: #FBFCFD; }");
  auto *taskLayout = new QVBoxLayout(taskTab);
  taskLayout->setContentsMargins(12, 12, 12, 12);
  taskLayout->setSpacing(8);

  auto *taskContentBox = new QFrame(taskTab);
  taskContentBox->setObjectName("taskContentBox");
  taskContentBox->setFrameShape(QFrame::NoFrame);
  taskContentBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  taskContentBox->setStyleSheet(
      "QFrame#taskContentBox { background: transparent; border: none; }");
  auto *taskContentLayout = new QVBoxLayout(taskContentBox);
  taskContentLayout->setContentsMargins(0, 0, 0, 0);
  taskContentLayout->setSpacing(8);

  auto *taskActionRow = new QHBoxLayout();
  taskActionRow->setContentsMargins(0, 0, 0, 0);
  taskActionRow->setSpacing(8);
  taskClearAllButton = new QPushButton("  Clear all", taskContentBox);
  taskStartStopButton = new QPushButton("  Start Queue", taskContentBox);
  taskLoadProjectButton = new QPushButton("  Load Project", taskContentBox);
  taskSaveProjectButton = new QPushButton("  Save Project", taskContentBox);
  const QSize taskActionButtonSize(126, 36);
  taskClearAllButton->setFixedSize(taskActionButtonSize);
  taskStartStopButton->setFixedSize(taskActionButtonSize);
  taskLoadProjectButton->setFixedSize(taskActionButtonSize);
  taskSaveProjectButton->setFixedSize(taskActionButtonSize);
  taskClearAllButton->setStyleSheet(redActionButtonStyle());
  taskStartStopButton->setStyleSheet(greenActionButtonStyle());
  taskLoadProjectButton->setStyleSheet(purpleActionButtonStyle());
  taskSaveProjectButton->setStyleSheet(orangeActionButtonStyle());
  taskClearAllButton->setCursor(Qt::PointingHandCursor);
  taskStartStopButton->setCursor(Qt::PointingHandCursor);
  taskLoadProjectButton->setCursor(Qt::PointingHandCursor);
  taskSaveProjectButton->setCursor(Qt::PointingHandCursor);
  taskStartStopButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
  taskLoadProjectButton->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
  taskSaveProjectButton->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
  taskClearAllButton->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));

  // Keep all four Task actions together as one centered button group.
  // Clear all is the rightmost button in that group, immediately after Save Project.
  taskActionRow->addStretch(1);
  taskActionRow->addWidget(taskStartStopButton);
  taskActionRow->addWidget(taskLoadProjectButton);
  taskActionRow->addWidget(taskSaveProjectButton);
  taskActionRow->addWidget(taskClearAllButton);
  taskActionRow->addStretch(1);

  queueEmptyLabel = new QLabel("No queued TTS tasks.", taskContentBox);
  queueEmptyLabel->setAlignment(Qt::AlignCenter);
  queueEmptyLabel->setStyleSheet(
      "color: #7A8793; font-size: 14px; padding: 24px;");

  auto *queueList = new QueueListWidget(taskContentBox);
  queueListWidget = queueList;
  queueListWidget->setObjectName("queueList");
  queueListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
  queueListWidget->setViewMode(QListView::IconMode);
  queueListWidget->setFlow(QListView::LeftToRight);
  queueListWidget->setWrapping(false);
  queueListWidget->setResizeMode(QListView::Fixed);
  queueListWidget->setMovement(QListView::Free);
  // Drag/drop is owned by QueueTaskBlock so the visible card itself is the
  // drag source and another visible card is the drop target.
  queueListWidget->setDragDropMode(QAbstractItemView::NoDragDrop);
  queueListWidget->setDragEnabled(false);
  queueListWidget->setAcceptDrops(false);
  queueListWidget->setDropIndicatorShown(false);
  queueListWidget->setSpacing(0);
  queueListWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  queueListWidget->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  queueListWidget->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  queueListWidget->setFrameShape(QFrame::NoFrame);
  queueListWidget->setStyleSheet(
      "QListWidget#queueList { background: transparent; outline: none; }"
      "QListWidget#queueList::item { background: transparent; border: none; }"
      "QListWidget#queueList::item:selected { background: transparent; border: none; }");
  queueList->setOrderChangedCallback([this]() {
    resequencePendingQueueTasks();
    refreshQueueNumbers();
    for (int row = 0; row < queueListWidget->count(); ++row) {
      if (QListWidgetItem *item = queueListWidget->item(row)) {
        refreshQueueItem(item->data(Qt::UserRole).toULongLong());
      }
    }
  });

  taskContentLayout->addLayout(taskActionRow);
  taskContentLayout->addWidget(queueEmptyLabel);
  taskContentLayout->addWidget(queueListWidget, 1);

  // Center the whole Task content region at approximately 80% of the tab width.
  // Card rows then fill from the left edge of this invisible centered box.
  auto *taskCenteredRow = new QHBoxLayout();
  taskCenteredRow->setContentsMargins(0, 0, 0, 0);
  taskCenteredRow->setSpacing(0);
  taskCenteredRow->addStretch(1);
  taskCenteredRow->addWidget(taskContentBox, 8);
  taskCenteredRow->addStretch(1);
  taskLayout->addLayout(taskCenteredRow, 1);

  // Dedicated queue progress stays on the Task tab. It occupies 60% of the
  // available Task-tab width and remains centered as the window resizes. The
  // TTS-tab progress bar is reserved for one-time Convert.
  auto *taskProgressFrame = new QFrame(taskTab);
  taskProgressFrame->setObjectName("taskProgressFrame");
  taskProgressFrame->setMinimumWidth(280);
  taskProgressFrame->setFixedHeight(62);
  taskProgressFrame->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  taskProgressFrame->setStyleSheet(
      "QFrame#taskProgressFrame { background: #FFFFFF; border: 1px solid #B8C4CF; "
      "border-radius: 7px; }"
      "QFrame#taskProgressFrame QLabel { border: none; background: transparent; "
      "color: #526779; font-size: 11px; font-weight: 600; }");
  auto *taskProgressLayout = new QVBoxLayout(taskProgressFrame);
  taskProgressLayout->setContentsMargins(9, 7, 9, 7);
  taskProgressLayout->setSpacing(5);
  auto *taskProgressInfoRow = new QHBoxLayout();
  taskProgressInfoRow->setContentsMargins(0, 0, 0, 0);
  taskProgressInfoRow->setSpacing(6);
  taskElapsedLabel = new QLabel("Elapsed: 0:00", taskProgressFrame);
  taskTotalLabel = new QLabel("Total: --", taskProgressFrame);
  taskElapsedLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  taskTotalLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  taskProgressInfoRow->addWidget(taskElapsedLabel, 1);
  taskProgressInfoRow->addWidget(taskTotalLabel, 1);
  taskProgress = new QProgressBar(taskProgressFrame);
  taskProgress->setRange(0, 100);
  taskProgress->setValue(0);
  taskProgress->setFormat("%p%");
  taskProgress->setTextVisible(true);
  taskProgress->setFixedHeight(20);
  taskProgress->setStyleSheet(
      "QProgressBar { background: #FFFFFF; border: 1px solid #AEBCC8; "
      "border-radius: 6px; text-align: center; color: #334A5C; font-weight: 600; }"
      "QProgressBar::chunk { background: #6FA8CF; border-radius: 5px; }");
  taskProgressLayout->addLayout(taskProgressInfoRow);
  taskProgressLayout->addWidget(taskProgress);

  auto *taskProgressCenteredRow = new QHBoxLayout();
  taskProgressCenteredRow->setContentsMargins(0, 0, 0, 0);
  taskProgressCenteredRow->setSpacing(0);
  taskProgressCenteredRow->addStretch(2);
  taskProgressCenteredRow->addWidget(taskProgressFrame, 6);
  taskProgressCenteredRow->addStretch(2);
  taskLayout->addLayout(taskProgressCenteredRow);

  // -----------------------------------------------------------------------
  // Speak tab. Independent pronunciation practice controls intentionally do
  // not change or depend on the main TTS toolbar selections.
  // -----------------------------------------------------------------------
  auto *speakTab = new QWidget(tabs);
  speakTab->setObjectName("speakPage");
  speakTab->setStyleSheet("QWidget#speakPage { background: #FBFCFE; }");
  auto *speakLayout = new QVBoxLayout(speakTab);
  speakLayout->setContentsMargins(12, 10, 12, 10);
  speakLayout->setSpacing(7);

  // Compact responsive Speak controls. Keep the controls themselves without a
  // surrounding group box so smaller windows retain vertical room for both
  // complete waveform frames.
  auto *speakSetupRow = new QHBoxLayout();
  speakSetupRow->setContentsMargins(8, 0, 8, 0);
  speakSetupRow->setSpacing(7);

  speakAccentCombo = new QComboBox(speakTab);
  speakAccentCombo->addItem("General American", "en-us");
  speakAccentCombo->addItem("British RP", "en-gb");
  speakAccentCombo->addItem("Mandarin Chinese", "zh");
  speakAccentCombo->addItem("Japanese", "ja");
  speakAccentCombo->addItem("Spanish", "es");
  speakAccentCombo->addItem("Vietnamese", "vi_VN");
  speakAccentCombo->setMaxVisibleItems(12);
  speakAccentCombo->setMinimumWidth(170);
  speakAccentCombo->setMaximumWidth(210);
  speakAccentCombo->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

  speakVoiceCombo = new QComboBox(speakTab);
  // Keep the closed control and the popup compact. The full language/voice
  // name remains available through item tooltips instead of forcing a wide
  // popup over the rest of the Speak page.
  speakVoiceCombo->setMaxVisibleItems(18);
  speakVoiceCombo->setFixedWidth(260);
  speakVoiceCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  speakVoiceCombo->view()->setFixedWidth(260);
  speakVoiceCombo->view()->setTextElideMode(Qt::ElideRight);

  // Match the Speak dropdowns to the rounded action-button design while
  // keeping both the closed controls and popup lists light and readable.
  const QString speakComboStyle = QStringLiteral(
      "QComboBox { color: #31495D; background: #FFFFFF; border: 1px solid #9DB9D5; "
      "border-radius: 5px; padding: 3px 30px 3px 9px; min-height: 26px; }"
      "QComboBox:hover { background: #FFFFFF; border-color: #6F9BC5; }"
      "QComboBox:focus { background: #FFFFFF; border-color: #6F9BC5; }"
      "QComboBox:disabled { color: #9AA3AB; background: #F7F8F9; border-color: #CDD3D8; }"
      "QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; "
      "width: 25px; border: 0; border-left: 1px solid #D7E0E7; "
      "border-top-right-radius: 5px; border-bottom-right-radius: 5px; background: #FAFBFC; }"
      "QComboBox::drop-down:hover { background: #F4F7F9; }"
      "QComboBox QAbstractItemView { background: #FFFFFF; color: #26323B; "
      "border: 1px solid #9DB9D5; selection-background-color: #E5F0FA; "
      "selection-color: #1F2933; outline: 0; }");
  speakAccentCombo->setStyleSheet(speakComboStyle);
  speakVoiceCombo->setStyleSheet(speakComboStyle);

  speakSpeedSlider = new QSlider(Qt::Horizontal, speakTab);
  speakSpeedSlider->setRange(25, 400);
  speakSpeedSlider->setValue(100);
  speakSpeedSlider->setSingleStep(1);
  speakSpeedSlider->setPageStep(10);
  speakSpeedSlider->setMinimumWidth(120);
  speakSpeedSlider->setMaximumWidth(190);
  speakSpeedSlider->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  speakSpeedSlider->setStyleSheet(
      "QSlider::groove:horizontal { height: 4px; background: #C8D2DB; border-radius: 2px; }"
      "QSlider::sub-page:horizontal { background: #4C91C4; border-radius: 2px; }"
      "QSlider::add-page:horizontal { background: #C8D2DB; border-radius: 2px; }"
      "QSlider::handle:horizontal { background: #2F7FB8; border: 1px solid #175C88; "
      "width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; }");

  speakSpeedSpinBox = new QDoubleSpinBox(speakTab);
  speakSpeedSpinBox->setRange(0.25, 4.00);
  speakSpeedSpinBox->setDecimals(2);
  speakSpeedSpinBox->setSingleStep(0.05);
  speakSpeedSpinBox->setValue(1.00);
  speakSpeedSpinBox->setSuffix("x");
  speakSpeedSpinBox->setKeyboardTracking(false);
  speakSpeedSpinBox->setButtonSymbols(QAbstractSpinBox::NoButtons);
  speakSpeedSpinBox->setAlignment(Qt::AlignCenter);
  speakSpeedSpinBox->setFixedSize(68, 26);
  speakSpeedSpinBox->setStyleSheet(
      "QDoubleSpinBox { background: #FFFFFF; border: 1px solid #CBD4DC; "
      "border-right: 0; border-top-left-radius: 4px; border-bottom-left-radius: 4px; "
      "border-top-right-radius: 0; border-bottom-right-radius: 0; padding: 1px 4px; }");

  speakSpeedDefaultButton = new QPushButton(speakTab);
  speakSpeedDefaultButton->setFixedSize(28, 26);
  speakSpeedDefaultButton->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
  speakSpeedDefaultButton->setIconSize(QSize(15, 15));
  speakSpeedDefaultButton->setToolTip("Reset Speak speed to 1.00x");
  speakSpeedDefaultButton->setStyleSheet(
      "QPushButton { background: #FFFFFF; border: 1px solid #CBD4DC; "
      "border-top-left-radius: 0; border-bottom-left-radius: 0; "
      "border-top-right-radius: 4px; border-bottom-right-radius: 4px; padding: 0; }"
      "QPushButton:hover { background: #F3F7FA; }");

  auto *speakSpeedEdit = new QHBoxLayout();
  speakSpeedEdit->setContentsMargins(0, 0, 0, 0);
  speakSpeedEdit->setSpacing(0);
  speakSpeedEdit->addWidget(speakSpeedSpinBox);
  speakSpeedEdit->addWidget(speakSpeedDefaultButton);

  // Center the entire Pronunciation / Voice / Speed control cluster.
  speakSetupRow->addStretch(1);
  speakSetupRow->addWidget(new QLabel("Pronunciation:", speakTab));
  speakSetupRow->addWidget(speakAccentCombo);
  speakSetupRow->addSpacing(4);
  speakSetupRow->addWidget(new QLabel("Voice:", speakTab));
  speakSetupRow->addWidget(speakVoiceCombo);
  speakSetupRow->addSpacing(4);
  speakSetupRow->addWidget(new QLabel("Speed:", speakTab));
  speakSetupRow->addWidget(speakSpeedSlider);
  speakSetupRow->addLayout(speakSpeedEdit);
  speakSetupRow->addStretch(1);

  auto *speakAiBox = new QGroupBox("AI Pronunciation", speakTab);
  auto *speakAiLayout = new QVBoxLayout(speakAiBox);
  speakAiLayout->setContentsMargins(8, 12, 8, 8);
  speakAiWaveform = new WaveformWidget(speakAiBox);
  speakAiWaveform->setMinimumHeight(44);
  speakAiWaveform->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  speakAiLayout->addWidget(speakAiWaveform, 1);

  auto *speakUserBox = new QGroupBox("Your Pronunciation", speakTab);
  auto *speakUserLayout = new QVBoxLayout(speakUserBox);
  speakUserLayout->setContentsMargins(8, 12, 8, 8);
  speakUserWaveform = new WaveformWidget(speakUserBox);
  speakUserWaveform->setMinimumHeight(44);
  speakUserWaveform->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  speakUserLayout->addWidget(speakUserWaveform, 1);

  auto *speakControlRow = new QHBoxLayout();
  speakControlRow->setContentsMargins(0, 0, 0, 0);
  speakControlRow->setSpacing(8);

  auto *speakMicBox = new QGroupBox("Your Speech", speakTab);
  speakMicBox->setObjectName("speakMicControlGroup");
  auto *speakMicRow = new QHBoxLayout(speakMicBox);
  speakMicRow->setContentsMargins(8, 12, 8, 8);
  speakMicRow->setSpacing(7);
  speakMicCombo = new QComboBox(speakMicBox);
  speakMicCombo->setFixedWidth(190);
  speakMicCombo->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  speakMicCombo->setMaxVisibleItems(16);
  speakMicCombo->setStyleSheet(speakComboStyle);
  // Refresh the Windows input-device list immediately before a mouse click
  // opens the popup, so newly connected/changed microphones are visible.
  speakMicCombo->installEventFilter(this);
  speakRecordButton = new QPushButton(QString::fromUtf8("🎙 Record"), speakMicBox);
  speakUserPlayButton = new QPushButton("Play", speakMicBox);
  speakUserStopButton = new QPushButton("Stop", speakMicBox);
  speakUserSaveButton = new QPushButton("Save", speakMicBox);
  speakRecordButton->setStyleSheet(redActionButtonStyle());
  speakUserPlayButton->setStyleSheet(greenActionButtonStyle());
  speakUserStopButton->setStyleSheet(orangeActionButtonStyle());
  speakUserSaveButton->setStyleSheet(blueActionButtonStyle());
  speakMicRow->addWidget(speakMicCombo);
  speakMicRow->addWidget(speakRecordButton);
  speakMicRow->addWidget(speakUserPlayButton);
  speakMicRow->addWidget(speakUserStopButton);
  speakMicRow->addWidget(speakUserSaveButton);
  speakMicRow->addStretch(1);

  auto *speakTtsBox = new QGroupBox("Artificial Speech", speakTab);
  speakTtsBox->setObjectName("speakArtificialSpeechGroup");
  auto *speakTtsRow = new QHBoxLayout(speakTtsBox);
  speakTtsRow->setContentsMargins(8, 12, 8, 8);
  speakTtsRow->setSpacing(7);
  speakAiConvertButton = new QPushButton("Convert", speakTtsBox);
  speakAiConvertButton->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));
  speakAiConvertButton->setIconSize(QSize(16, 16));
  speakAiPlayButton = new QPushButton("Play", speakTtsBox);
  speakAiStopButton = new QPushButton("Stop", speakTtsBox);
  speakAiSaveButton = new QPushButton("Save", speakTtsBox);
  speakAiConvertButton->setStyleSheet(purpleActionButtonStyle());
  speakAiPlayButton->setStyleSheet(greenActionButtonStyle());
  speakAiStopButton->setStyleSheet(orangeActionButtonStyle());
  speakAiSaveButton->setStyleSheet(blueActionButtonStyle());
  speakTtsRow->addWidget(speakAiConvertButton);
  speakTtsRow->addWidget(speakAiPlayButton);
  speakTtsRow->addWidget(speakAiStopButton);
  speakTtsRow->addWidget(speakAiSaveButton);
  speakProgress = new QProgressBar(speakTtsBox);
  speakProgress->setRange(0, 100);
  speakProgress->setValue(0);
  speakProgress->setTextVisible(false);
  // Keep lesson/microphone dropdown widths stable on narrow windows. The
  // progress bar is the elastic part of this row and shrinks first.
  speakProgress->setMinimumWidth(28);
  speakProgress->setMaximumWidth(220);
  speakProgress->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  speakTtsRow->addWidget(speakProgress, 1);

  // Lesson phrase/translation data stay logically separate even though the
  // gray English translation is rendered inside Training Text. Only the native
  // phrase is ever sent to pronunciation conversion or TTS synthesis.
  auto *speakLessonBox = new QGroupBox("Basic Lesson", speakTab);
  speakLessonBox->setObjectName("speakBasicLessonGroup");
  auto *speakLessonRow = new QHBoxLayout(speakLessonBox);
  speakLessonRow->setContentsMargins(8, 12, 8, 8);
  auto *speakLessonCombo = new QComboBox(speakLessonBox);
  speakLessonCombo->setObjectName("speakBasicLessonCombo");
  speakLessonCombo->setFixedWidth(170);
  speakLessonCombo->setMaxVisibleItems(11);
  speakLessonCombo->setStyleSheet(speakComboStyle);
  speakLessonRow->addWidget(speakLessonCombo);

  const QString speakControlGroupStyle = QStringLiteral(
      "QGroupBox { border: 1px solid #C3CED8; border-radius: 8px; margin-top: 8px; background: #FBFCFE; }"
      "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top center; padding: 0 7px; }");
  speakMicBox->setStyleSheet(speakControlGroupStyle);
  speakTtsBox->setStyleSheet(speakControlGroupStyle);
  speakLessonBox->setStyleSheet(speakControlGroupStyle);
  speakMicBox->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
  speakTtsBox->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
  speakLessonBox->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
  // Center all three control sections as one row: Your Speech, Artificial
  // Speech, then Basic Lesson.
  speakControlRow->addStretch(1);
  speakControlRow->addWidget(speakMicBox);
  speakControlRow->addWidget(speakTtsBox);
  speakControlRow->addWidget(speakLessonBox);
  speakControlRow->addStretch(1);

  auto *speakTextBox = new QGroupBox("Training Text", speakTab);
  auto *speakTextLayout = new QVBoxLayout(speakTextBox);
  speakTextLayout->setContentsMargins(8, 12, 8, 8);
  speakTextEdit = new QTextEdit(speakTextBox);
  speakTextEdit->setAcceptRichText(false);
  speakTextEdit->setPlaceholderText("Type a short phrase to practice.");
  speakTextEdit->setMinimumHeight(32);
  speakTextEdit->setMaximumHeight(90);
  speakTextEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  speakTextEdit->setStyleSheet("QTextEdit { background: #FFFFFF; }");
  speakTextLayout->addWidget(speakTextEdit);

  auto reloadSpeakBasicLessons = [this, speakLessonCombo]() {
    const QSignalBlocker blocker(speakLessonCombo);
    speakLessonCombo->clear();
    speakLessonCombo->addItem(QStringLiteral("Choose Lesson"));
    const QVector<SpeakBasicLesson> lessons = speakBasicLessonsFor(currentSpeakAccentCode());
    for (const SpeakBasicLesson &lesson : lessons) {
      speakLessonCombo->addItem(lesson.label);
      const int row = speakLessonCombo->count() - 1;
      speakLessonCombo->setItemData(row, lesson.phrase, Qt::UserRole);
      speakLessonCombo->setItemData(row, lesson.english, Qt::UserRole + 1);
      const QString tip = lesson.english.isEmpty()
          ? lesson.phrase
          : QStringLiteral("%1\n%2").arg(lesson.phrase, lesson.english);
      speakLessonCombo->setItemData(row, tip, Qt::ToolTipRole);
    }
    speakLessonCombo->setCurrentIndex(0);
    if (speakTextEdit != nullptr) {
      const QString previousPhrase =
          speakTextEdit->property("basicLessonPhrase").toString();
      if (!previousPhrase.isEmpty()) {
        speakTextEdit->setProperty("basicLessonLoading", true);
        speakTextEdit->setPlainText(previousPhrase);
        speakTextEdit->setMinimumHeight(32);
        speakTextEdit->setProperty("basicLessonLoading", false);
      }
      speakTextEdit->setProperty("basicLessonPhrase", QString());
      speakTextEdit->setProperty("basicLessonTranslation", QString());
    }
  };
  reloadSpeakBasicLessons();

  speakGuideBox = new QGroupBox("IPA", speakTab);
  auto *speakGuideLayout = new QVBoxLayout(speakGuideBox);
  speakGuideLayout->setContentsMargins(8, 12, 8, 8);
  speakGuideEdit = new QTextEdit(speakGuideBox);
  speakGuideEdit->setReadOnly(true);
  speakGuideEdit->setPlaceholderText("IPA updates automatically while you type.");
  speakGuideEdit->setMinimumHeight(32);
  speakGuideEdit->setMaximumHeight(76);
  speakGuideEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  speakGuideLayout->addWidget(speakGuideEdit);

  // Retain the status sink for existing Speak operations without consuming a
  // visible row in the training UI.
  speakStatusLabel = new QLabel(speakTab);
  speakStatusLabel->hide();

  speakLayout->addLayout(speakSetupRow);
  speakLayout->addWidget(speakAiBox, 1);
  speakLayout->addWidget(speakUserBox, 1);
  speakLayout->addLayout(speakControlRow);
  speakLayout->addWidget(speakTextBox);
  // Keep the IPA/Pinyin/Romaji/Vietnamese guide directly below Training Text.
  speakLayout->addWidget(speakGuideBox);

  // -----------------------------------------------------------------------
  // Setting tab.
  // -----------------------------------------------------------------------
  auto *settingsTab = new QWidget(tabs);
  settingsTab->setObjectName("settingsPage");
  settingsTab->setStyleSheet("QWidget#settingsPage { background: #FBFBFB; }");
  auto *settingsLayout = new QVBoxLayout(settingsTab);
  settingsLayout->setContentsMargins(14, 14, 14, 14);
  settingsLayout->setSpacing(10);

  auto *performanceBox = new QGroupBox("Performance", settingsTab);
  auto *performanceGrid = new QGridLayout(performanceBox);
  threadsCombo = new QComboBox(performanceBox);
  const int idealThreads = std::max(1, QThread::idealThreadCount());
  threadsCombo->addItem(QString("Auto / Max (%1)").arg(idealThreads), 0);
  for (int i = 1; i <= idealThreads; ++i) {
    threadsCombo->addItem(QString::number(i), i);
  }
  refreshButton = new QPushButton("Refresh Resources", performanceBox);
  threadsCombo->setFixedWidth(220);
  refreshButton->setFixedWidth(132);
  performanceGrid->addWidget(new QLabel("CPU threads:", performanceBox), 0, 0);
  performanceGrid->addWidget(threadsCombo, 0, 1);
  performanceGrid->addWidget(refreshButton, 0, 2);
  performanceGrid->setColumnStretch(3, 1);

  auto *speakPerformanceBox = new QGroupBox("Speak", settingsTab);
  auto *speakPerformanceGrid = new QGridLayout(speakPerformanceBox);
  speakBackendCombo = new QComboBox(speakPerformanceBox);
  speakBackendCombo->addItem("CPU", static_cast<int>(KOKORO_BACKEND_CPU));
  speakBackendCombo->addItem("GPU (Vulkan)", static_cast<int>(KOKORO_BACKEND_VULKAN));
  speakBackendCombo->setFixedWidth(220);
  speakThreadsCombo = new QComboBox(speakPerformanceBox);
  speakThreadsCombo->addItem(QString("Auto / Max (%1)").arg(idealThreads), 0);
  for (int i = 1; i <= idealThreads; ++i) {
    speakThreadsCombo->addItem(QString::number(i), i);
  }
  speakThreadsCombo->setFixedWidth(220);
  speakPerformanceGrid->addWidget(new QLabel("Hardware:", speakPerformanceBox), 0, 0);
  speakPerformanceGrid->addWidget(speakBackendCombo, 0, 1);
  speakPerformanceGrid->addWidget(new QLabel("CPU threads:", speakPerformanceBox), 1, 0);
  speakPerformanceGrid->addWidget(speakThreadsCombo, 1, 1);
  speakPerformanceGrid->setColumnStretch(2, 1);

  auto *textAppearanceBox = new QGroupBox("TTS Text", settingsTab);
  auto *textAppearanceGrid = new QGridLayout(textAppearanceBox);
  textAppearanceGrid->setContentsMargins(10, 13, 10, 9);
  textAppearanceGrid->setHorizontalSpacing(8);
  textAppearanceGrid->setVerticalSpacing(0);
  ttsFontCombo = new QComboBox(textAppearanceBox);
  ttsFontCombo->setEditable(false);
  ttsFontCombo->setMaxVisibleItems(5);
  ttsFontCombo->setFixedWidth(260);
  ttsFontCombo->addItems({
      QStringLiteral("Verdana"),
      QStringLiteral("Arial"),
      QStringLiteral("Segoe UI"),
      QStringLiteral("Tahoma"),
      QStringLiteral("Times New Roman")});
  ttsFontSizeSpin = new QSpinBox(textAppearanceBox);
  ttsFontSizeSpin->setRange(8, 48);
  ttsFontSizeSpin->setSuffix(" pt");
  ttsFontSizeSpin->setButtonSymbols(QAbstractSpinBox::NoButtons);
  ttsFontSizeSpin->setAlignment(Qt::AlignCenter);
  ttsFontSizeSpin->setFixedWidth(82);
  ttsFontSizeSpin->setValue(12);
  textAppearanceGrid->addWidget(new QLabel("Font:", textAppearanceBox), 0, 0);
  textAppearanceGrid->addWidget(ttsFontCombo, 0, 1);
  textAppearanceGrid->addWidget(new QLabel("Size:", textAppearanceBox), 0, 2);
  textAppearanceGrid->addWidget(ttsFontSizeSpin, 0, 3);
  textAppearanceGrid->setColumnStretch(4, 1);

  auto *playbackSettingsBox = new QGroupBox("Playback", settingsTab);
  auto *playbackSettingsLayout = new QVBoxLayout(playbackSettingsBox);
  autoPlaybackCheckBox = new QCheckBox("Auto-play after conversion", playbackSettingsBox);
  autoPlaybackCheckBox->setFocusPolicy(Qt::NoFocus);
  autoPlaybackCheckBox->setChecked(true);
  playbackSettingsLayout->addWidget(autoPlaybackCheckBox);

  auto *audioOutputBox = new QGroupBox("Audio Output", settingsTab);
  auto *audioOutputGrid = new QGridLayout(audioOutputBox);
  audioOutputGrid->setContentsMargins(10, 13, 10, 9);
  audioOutputGrid->setHorizontalSpacing(8);
  audioOutputGrid->setVerticalSpacing(7);

  singleCodecCombo = new QComboBox(audioOutputBox);
  singleCodecCombo->addItem("MP3", "mp3");
  singleCodecCombo->addItem("M4A (AAC)", "m4a");
  singleCodecCombo->addItem("WAV (PCM16)", "wav");
  queueCodecCombo = new QComboBox(audioOutputBox);
  queueCodecCombo->addItem("MP3", "mp3");
  queueCodecCombo->addItem("M4A (AAC)", "m4a");
  queueCodecCombo->addItem("WAV (PCM16)", "wav");

  singleBitrateCombo = new QComboBox(audioOutputBox);
  queueBitrateCombo = new QComboBox(audioOutputBox);
  const QList<int> supportedBitrates = {64, 96, 128, 160, 192, 256, 320};
  for (int bitrate : supportedBitrates) {
    const QString label = QString("%1 kbps").arg(bitrate);
    singleBitrateCombo->addItem(label, bitrate);
    queueBitrateCombo->addItem(label, bitrate);
  }
  singleBitrateCombo->setCurrentIndex(singleBitrateCombo->findData(192));
  queueBitrateCombo->setCurrentIndex(queueBitrateCombo->findData(192));

  singleCodecCombo->setFixedWidth(180);
  queueCodecCombo->setFixedWidth(180);
  singleBitrateCombo->setFixedWidth(112);
  queueBitrateCombo->setFixedWidth(112);

  queueOutputFolderEdit = new QLineEdit(audioOutputBox);
  queueOutputFolderEdit->setText(defaultQueueOutputFolder());
  queueOutputFolderEdit->setMinimumWidth(320);
  queueOutputFolderEdit->setMaximumWidth(600);
  queueOutputFolderBrowseButton = new QPushButton("Browse...", audioOutputBox);
  queueOutputFolderBrowseButton->setFixedWidth(92);

  audioOutputGrid->addWidget(new QLabel("One-time codec:", audioOutputBox), 0, 0);
  audioOutputGrid->addWidget(singleCodecCombo, 0, 1);
  audioOutputGrid->addWidget(new QLabel("Bit-rate:", audioOutputBox), 0, 2);
  audioOutputGrid->addWidget(singleBitrateCombo, 0, 3);
  audioOutputGrid->addWidget(new QLabel("Queue codec:", audioOutputBox), 1, 0);
  audioOutputGrid->addWidget(queueCodecCombo, 1, 1);
  audioOutputGrid->addWidget(new QLabel("Bit-rate:", audioOutputBox), 1, 2);
  audioOutputGrid->addWidget(queueBitrateCombo, 1, 3);
  audioOutputGrid->addWidget(new QLabel("Queue output folder:", audioOutputBox), 2, 0);
  audioOutputGrid->addWidget(queueOutputFolderEdit, 2, 1, 1, 3);
  audioOutputGrid->addWidget(queueOutputFolderBrowseButton, 2, 4);
  audioOutputGrid->setColumnStretch(5, 1);

  auto *restoreDefaultsBox = new QGroupBox("Restore Defaults", settingsTab);
  auto *restoreDefaultsLayout = new QHBoxLayout(restoreDefaultsBox);
  restoreDefaultsButton = new QPushButton("Restore Default Settings", restoreDefaultsBox);
  restoreDefaultsButton->setFixedWidth(150);
  restoreDefaultsLayout->addWidget(restoreDefaultsButton);
  restoreDefaultsLayout->addStretch(1);

  settingsLayout->addWidget(performanceBox);
  settingsLayout->addWidget(speakPerformanceBox);
  settingsLayout->addWidget(textAppearanceBox);
  settingsLayout->addWidget(playbackSettingsBox);
  settingsLayout->addWidget(audioOutputBox);
  settingsLayout->addWidget(restoreDefaultsBox);
  settingsLayout->addStretch(1);

  // -----------------------------------------------------------------------
  // About tab. FlyingBytesPro-inspired layout adapted to FlyingWaves.
  // -----------------------------------------------------------------------
  auto *aboutTab = new QWidget(tabs);
  aboutTab->setObjectName("aboutPage");
  aboutTab->setStyleSheet("QWidget#aboutPage { background: #FFFFFF; }");
  auto *aboutLayout = new QVBoxLayout(aboutTab);
  aboutLayout->setContentsMargins(24, 18, 24, 18);

  auto *aboutContent = new QHBoxLayout();
  aboutContent->setContentsMargins(0, 0, 0, 0);
  aboutContent->setSpacing(100);
  aboutContent->addStretch(1);

  auto *donationSection = new QWidget(aboutTab);
  donationSection->setFixedWidth(300);
  auto *donationLayout = new QVBoxLayout(donationSection);
  donationLayout->setContentsMargins(0, 0, 0, 0);
  donationLayout->addStretch(1);

  auto *coffeeButton = new QToolButton(donationSection);
  coffeeButton->setText("Buy Me a Coffee");
  const QString coffeeImagePath =
      QDir(findResourcesDirectory()).filePath("ui/Pigeon_Coffee.png");
  if (QFileInfo::exists(coffeeImagePath)) {
    coffeeButton->setIcon(QIcon(coffeeImagePath));
  }
  coffeeButton->setIconSize(QSize(240, 234));
  coffeeButton->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
  coffeeButton->setFixedSize(275, 285);
  coffeeButton->setFocusPolicy(Qt::NoFocus);
  coffeeButton->setCursor(Qt::PointingHandCursor);
  coffeeButton->setToolTip("Support FlyingWaves TTS Pro");
  coffeeButton->setStyleSheet(
      "QToolButton { border: none; border-radius: 12px; background: transparent; "
      "font-size: 15px; font-weight: 700; color: #8A4F08; padding: 4px; }"
      "QToolButton:hover { background: rgba(184, 134, 11, 22); }"
      "QToolButton:pressed { background: rgba(184, 134, 11, 42); "
      "padding-left: 6px; padding-top: 6px; padding-right: 2px; padding-bottom: 2px; }");
  donationLayout->addWidget(coffeeButton, 0, Qt::AlignCenter);
  donationLayout->addStretch(1);

  auto *aboutSection = new QWidget(aboutTab);
  aboutSection->setMaximumWidth(760);
  auto *aboutInfo = new QVBoxLayout(aboutSection);
  aboutInfo->setContentsMargins(0, 0, 0, 0);
  aboutInfo->setSpacing(8);

  auto *aboutTop = new QWidget(aboutSection);
  auto *aboutTopLayout = new QHBoxLayout(aboutTop);
  aboutTopLayout->setContentsMargins(0, 0, 0, 0);
  aboutTopLayout->setSpacing(18);

  auto *titleBlock = new QWidget(aboutTop);
  auto *titleLayout = new QVBoxLayout(titleBlock);
  titleLayout->setContentsMargins(0, 0, 0, 0);
  titleLayout->setSpacing(5);
  titleLayout->addStretch(1);

  auto *aboutTitle = new QLabel("FlyingWaves TTS Pro V3.2.20", titleBlock);
  aboutTitle->setAlignment(Qt::AlignCenter);
  aboutTitle->setStyleSheet("font-size: 25px; font-weight: 700; color: #174F8A;");
  titleLayout->addWidget(aboutTitle);

  auto *aboutAuthor = new QLabel(
      "by Flyandance JZ from San Francisco, 2026", titleBlock);
  aboutAuthor->setAlignment(Qt::AlignCenter);
  titleLayout->addWidget(aboutAuthor);
  titleLayout->addStretch(1);

  auto *ttsLogo = new QToolButton(aboutTop);
  const QString ttsLogoPath = QDir(findResourcesDirectory()).filePath("ui/FD-TTS.png");
  if (QFileInfo::exists(ttsLogoPath)) {
    ttsLogo->setIcon(QIcon(ttsLogoPath));
  }
  ttsLogo->setIconSize(QSize(112, 112));
  ttsLogo->setToolButtonStyle(Qt::ToolButtonIconOnly);
  ttsLogo->setFixedSize(120, 120);
  ttsLogo->setFocusPolicy(Qt::NoFocus);
  ttsLogo->setCursor(Qt::PointingHandCursor);
  ttsLogo->setToolTip("Open FlyingWaves TTS Pro on GitHub");
  ttsLogo->setStyleSheet(
      "QToolButton { border: none; border-radius: 10px; background: transparent; padding: 4px; }"
      "QToolButton:hover { background: #F2F7FC; }"
      "QToolButton:pressed { background: #E5EFF8; }");

  auto *aboutLogo = new QLabel(aboutTop);
  const QString aboutLogoPath = QDir(findResourcesDirectory()).filePath("ui/FD-Icon.png");
  if (QFileInfo::exists(aboutLogoPath)) {
    aboutLogo->setPixmap(QPixmap(aboutLogoPath).scaled(112, 112, Qt::KeepAspectRatio,
                                                       Qt::SmoothTransformation));
  }
  aboutLogo->setFixedSize(120, 120);
  aboutLogo->setAlignment(Qt::AlignCenter);

  aboutTopLayout->addWidget(ttsLogo, 0, Qt::AlignLeft | Qt::AlignVCenter);
  aboutTopLayout->addWidget(titleBlock, 1);
  aboutTopLayout->addWidget(aboutLogo, 0, Qt::AlignRight | Qt::AlignVCenter);
  aboutInfo->addWidget(aboutTop);

  const QStringList featureLines = {
      "4 AI TTS engines — Kokoro, ZipVoice, KittenTTS, and Piper, with multiple model sizes and voice options.",
      "24 languages supported, with separate US and UK English options: English, Chinese, Japanese, Hindi, Spanish, Portuguese, Italian, French, Vietnamese, Korean, Urdu, Malayalam, Indonesian, Russian, Ukrainian, Persian, Arabic, Georgian, Polish, Swedish, Bulgarian, German, Telugu, and Hungarian.",
      "78 built-in voices — 53 Kokoro voices, 8 KittenTTS voices, and 17 curated Piper voices, plus custom ZipVoice voices.",
      "AI voice cloning — create and save reusable ZipVoice voices for English US, English UK, and Chinese, or use a one-time custom reference voice.",
      "Speak Training — practice General American, British RP, Mandarin Chinese, Japanese, Spanish, and Vietnamese with AI pronunciation, microphone recording, IPA, Pinyin, Romaji, and pronunciation guides.",
      "Batch TTS and portable projects — queue multiple voices and texts, reorder tasks, track progress and timing, and save or reload complete .fwp projects.",
      "Local audio workflow — synthesize and play speech locally, view waveforms, and export generated audio as WAV, MP3, or M4A without regenerating it.",
      "Open source — FlyingWaves TTS Pro is released under the GNU GPL-3.0-or-later license."};
  QString featuresHtml = "<b>Key Features</b><br>";
  for (const QString &feature : featureLines) {
    featuresHtml += QString("&bull; %1<br>").arg(feature.toHtmlEscaped());
  }
  if (featuresHtml.endsWith("<br>")) featuresHtml.chop(4);

  auto *featuresLabel = new QLabel(featuresHtml, aboutSection);
  featuresLabel->setTextFormat(Qt::RichText);
  featuresLabel->setWordWrap(true);
  featuresLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  featuresLabel->setMaximumWidth(760);
  aboutInfo->addWidget(featuresLabel);

  aboutInfo->addStretch(1);

  aboutContent->addWidget(donationSection, 0, Qt::AlignVCenter);
  aboutContent->addWidget(aboutSection, 0, Qt::AlignVCenter);
  aboutContent->addStretch(1);
  aboutLayout->addLayout(aboutContent, 1);

  connect(coffeeButton, &QToolButton::clicked, this, []() {
    QDesktopServices::openUrl(QUrl(
        "https://paypal.me/flyandance?country.x=US&locale.x=en_US"));
  });
  connect(ttsLogo, &QToolButton::clicked, this, []() {
    QDesktopServices::openUrl(QUrl(
        "https://github.com/flyandancexo/FlyingWaves-TTS-Pro"));
  });


  tabs->addTab(ttsTab, "TTS");
  tabs->addTab(taskTab, "Task");
  tabs->addTab(speakTab, "Speak");
  tabs->addTab(settingsTab, "Setting");
  tabs->addTab(aboutTab, "About");

  rootLayout->addWidget(tabs, 1);
  setCentralWidget(central);

  ipaConverter = std::make_unique<IpaConverter>(findResourcesDirectory());
  microphoneRecorder = std::make_unique<MicrophoneRecorder>();

  speakGuideTimer = new QTimer(this);
  speakGuideTimer->setSingleShot(true);
  speakGuideTimer->setInterval(300);
  speakRecordUiTimer = new QTimer(this);
  speakRecordUiTimer->setInterval(100);
  speakPlaybackTimer = new QTimer(this);
  speakPlaybackTimer->setInterval(40);

  connect(convertButton, &QToolButton::clicked,
          this, &MainWindow::convertOrCancel);
  connect(queueButton, &QToolButton::clicked,
          this, &MainWindow::handleQueueButton);
  connect(saveButton, &QPushButton::clicked,
          this, &MainWindow::saveAudio);
  connect(taskClearAllButton, &QPushButton::clicked,
          this, &MainWindow::clearQueuedTasks);
  connect(taskStartStopButton, &QPushButton::clicked, this, [this]() {
    if (queueRunActive || queueProcessing || queueWatcher.isRunning()) {
      stopQueuedTasks();
    } else {
      startQueuedTasks();
    }
  });
  connect(taskLoadProjectButton, &QPushButton::clicked,
          this, &MainWindow::loadProject);
  connect(taskSaveProjectButton, &QPushButton::clicked,
          this, &MainWindow::saveProject);
  connect(playPauseButton, &QPushButton::clicked,
          this, &MainWindow::playOrPauseBuffer);
  connect(stopButton, &QPushButton::clicked,
          this, &MainWindow::stopBuffer);
  connect(refreshButton, &QPushButton::clicked,
          this, &MainWindow::refreshResources);
  connect(restoreDefaultsButton, &QPushButton::clicked,
          this, &MainWindow::restoreDefaults);
  connect(queueOutputFolderBrowseButton, &QPushButton::clicked,
          this, &MainWindow::browseQueueOutputFolder);
  connect(queueOutputFolderEdit, &QLineEdit::editingFinished, this, [this]() {
    resequencePendingQueueTasks();
    refreshQueueNumbers();
    saveSettings();
  });
  connect(speakAccentCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this, reloadSpeakBasicLessons](int) {
            stopSpeakPlayback(true);
            refreshSpeakVoices();
            reloadSpeakBasicLessons();
            updateSpeakGuide();
            speakAiPcm16.clear();
            speakAiSampleRate = 0;
            if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
            updateSpeakControls();
            saveSettings();
          });
  connect(speakVoiceCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            stopSpeakPlayback(true);
            speakAiPcm16.clear();
            speakAiSampleRate = 0;
            if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
            updateSpeakControls();
            saveSettings();
          });
  connect(speakLessonCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this, speakLessonCombo](int index) {
            if (speakTextEdit == nullptr) return;
            if (index <= 0) {
              const QString previousPhrase =
                  speakTextEdit->property("basicLessonPhrase").toString();
              if (!previousPhrase.isEmpty()) {
                speakTextEdit->setProperty("basicLessonLoading", true);
                speakTextEdit->setPlainText(previousPhrase);
                speakTextEdit->setMinimumHeight(32);
                speakTextEdit->setProperty("basicLessonLoading", false);
              }
              speakTextEdit->setProperty("basicLessonPhrase", QString());
              speakTextEdit->setProperty("basicLessonTranslation", QString());
              return;
            }

            const QString phrase = speakLessonCombo->itemData(index, Qt::UserRole).toString();
            const QString english = speakLessonCombo->itemData(index, Qt::UserRole + 1).toString();
            if (phrase.isEmpty()) return;

            // Keep only the native phrase as synthesis/pronunciation input. The
            // optional English translation is rendered as a gray second line
            // inside Training Text, but is stored separately and never sent to
            // TTS or the pronunciation converter.
            speakTextEdit->setProperty("basicLessonLoading", true);
            speakTextEdit->setProperty("basicLessonPhrase", phrase);
            speakTextEdit->setProperty("basicLessonTranslation", english);
            if (english.isEmpty()) {
              speakTextEdit->setMinimumHeight(32);
              speakTextEdit->setPlainText(phrase);
            } else {
              speakTextEdit->setMinimumHeight(48);
              speakTextEdit->setHtml(QStringLiteral(
                  "<div style=\"color:#1F2933; margin:0;\">%1</div>"
                  "<div style=\"color:#7A7A7A; margin:0;\">%2</div>")
                  .arg(phrase.toHtmlEscaped(), english.toHtmlEscaped()));
            }
            speakTextEdit->setProperty("basicLessonLoading", false);
          });
  connect(speakTextEdit, &QTextEdit::textChanged, this,
          [this, speakLessonCombo]() {
    // Any manual edit leaves lesson mode. If a lesson translation was visible
    // inside the editor, discard that gray second line and preserve only the
    // user's edited first/native line as ordinary Training Text.
    if (!speakTextEdit->property("basicLessonLoading").toBool()) {
      const bool hadLesson = !speakTextEdit->property("basicLessonPhrase").toString().isEmpty();
      if (hadLesson) {
        const QString editedTrainingText = speakTextEdit->toPlainText().section('\n', 0, 0);
        speakTextEdit->setProperty("basicLessonLoading", true);
        speakTextEdit->setProperty("basicLessonPhrase", QString());
        speakTextEdit->setProperty("basicLessonTranslation", QString());
        speakTextEdit->setPlainText(editedTrainingText);
        speakTextEdit->setMinimumHeight(32);
        QTextCursor cursor = speakTextEdit->textCursor();
        cursor.movePosition(QTextCursor::End);
        speakTextEdit->setTextCursor(cursor);
        speakTextEdit->setProperty("basicLessonLoading", false);
      }
      if (speakLessonCombo->currentIndex() != 0) {
        const QSignalBlocker blocker(speakLessonCombo);
        speakLessonCombo->setCurrentIndex(0);
      }
    }
    stopSpeakPlayback(true);
    if (speakGuideTimer != nullptr) speakGuideTimer->start();
    speakAiPcm16.clear();
    speakAiSampleRate = 0;
    if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
    updateSpeakControls();
  });
  connect(speakGuideTimer, &QTimer::timeout,
          this, &MainWindow::updateSpeakGuide);
  connect(speakRecordUiTimer, &QTimer::timeout,
          this, &MainWindow::updateSpeakRecordingWaveform);
  connect(speakPlaybackTimer, &QTimer::timeout,
          this, &MainWindow::updateSpeakPlaybackPosition);
  connect(speakRecordButton, &QPushButton::clicked,
          this, &MainWindow::startSpeakRecording);
  connect(speakUserPlayButton, &QPushButton::clicked,
          this, &MainWindow::playSpeakUser);
  connect(speakUserStopButton, &QPushButton::clicked,
          this, &MainWindow::stopSpeakUser);
  connect(speakUserSaveButton, &QPushButton::clicked,
          this, &MainWindow::saveSpeakUser);
  connect(speakAiConvertButton, &QPushButton::clicked,
          this, &MainWindow::generateSpeakAi);
  connect(speakAiPlayButton, &QPushButton::clicked,
          this, &MainWindow::playSpeakAi);
  connect(speakAiStopButton, &QPushButton::clicked,
          this, &MainWindow::stopSpeakAi);
  connect(speakAiSaveButton, &QPushButton::clicked,
          this, &MainWindow::saveSpeakAi);
  connect(speakAiWaveform, &WaveformWidget::seekRequested, this, [this](double ratio) {
    if (!speakAiPcm16.isEmpty()) {
      playSpeakAudio(speakAiPcm16, speakAiSampleRate, speakAiWaveform, ratio);
    }
  });
  connect(speakUserWaveform, &WaveformWidget::seekRequested, this, [this](double ratio) {
    if (!speakUserPcm16.isEmpty()) {
      playSpeakAudio(speakUserPcm16, speakUserSampleRate, speakUserWaveform, ratio);
    }
  });
  connect(tabs, &QTabWidget::currentChanged,
          this, [this](int index) { updateQueueButtonForTab(index); });
  connect(singleCodecCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            if (singleBitrateCombo != nullptr) {
              singleBitrateCombo->setEnabled(currentSingleAudioCodec() != QStringLiteral("wav"));
            }
          });
  connect(queueCodecCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            if (queueBitrateCombo != nullptr) {
              queueBitrateCombo->setEnabled(
                  !queueProcessing && !queueRunActive &&
                  currentQueueAudioCodec() != QStringLiteral("wav"));
            }
            if (queueListWidget != nullptr) {
              for (int row = 0; row < queueListWidget->count(); ++row) {
                if (QListWidgetItem *item = queueListWidget->item(row)) {
                  refreshQueueItem(item->data(Qt::UserRole).toULongLong());
                }
              }
            }
          });

  connect(&watcher, &QFutureWatcher<SynthesisResult>::finished,
          this, &MainWindow::synthesisFinished);
  connect(&queueWatcher, &QFutureWatcher<SynthesisResult>::finished,
          this, &MainWindow::queueSynthesisFinished);
  connect(&queueWatcher, &QFutureWatcher<SynthesisResult>::progressValueChanged,
          this, [this](int value) {
            if (!queueProcessing || activeQueueTaskId == 0) return;
            auto it = queueTasks.find(activeQueueTaskId);
            if (it == queueTasks.end()) return;
            if (it->state == QueueTaskState::Canceling || queueStopRequested) return;
            const int taskPercent = std::clamp(value, 0, 100);
            it->statusText = QString("Processing %1%").arg(taskPercent);
            if (queueRunActive && queueRunTotalTasks > 0) {
              const int overall = std::clamp(
                  (queueRunCompletedTasks * 100 + taskPercent) / queueRunTotalTasks,
                  0, 100);
              if (taskProgress != nullptr) {
                taskProgress->setRange(0, 100);
                taskProgress->setValue(overall);
                taskProgress->setFormat("%p%");
                taskProgress->setTextVisible(true);
              }
            }
            refreshQueueItem(activeQueueTaskId);
          });
  connect(&queueWatcher, &QFutureWatcher<SynthesisResult>::progressTextChanged,
          this, [this](const QString &text) {
            if (!queueProcessing || activeQueueTaskId == 0) return;
            auto it = queueTasks.find(activeQueueTaskId);
            if (it == queueTasks.end()) return;
            if (it->state == QueueTaskState::Canceling || queueStopRequested) return;
            if (!text.trimmed().isEmpty()) it->statusText = text.trimmed();
            refreshQueueItem(activeQueueTaskId);
          });
  connect(&watcher, &QFutureWatcher<SynthesisResult>::progressTextChanged,
          this, [this](const QString &text) {
            workerProgressText = text;
            updateGenerationUi();
          });
  connect(&watcher, &QFutureWatcher<SynthesisResult>::progressValueChanged,
          this, [this](int value) {
            if (!busy) return;
            generationProgress->setRange(0, 100);
            generationProgress->setValue(std::clamp(value, 0, 100));
            generationProgress->setFormat("%p%");
          });

  connect(&speakWatcher, &QFutureWatcher<SynthesisResult>::finished,
          this, &MainWindow::speakAiFinished);
  connect(&speakWatcher, &QFutureWatcher<SynthesisResult>::progressValueChanged,
          this, [this](int value) {
            if (speakProgress == nullptr) return;
            speakProgress->setRange(0, 100);
            speakProgress->setValue(std::clamp(value, 0, 100));
          });
  connect(&speakWatcher, &QFutureWatcher<SynthesisResult>::progressTextChanged,
          this, [this](const QString &text) {
            if (speakStatusLabel != nullptr && !text.trimmed().isEmpty()) {
              speakStatusLabel->setText(text.trimmed());
            }
          });

  connect(textEdit, &QTextEdit::textChanged, this, [this]() {
    updateWordCount();
    invalidateBuffer();
  });
  connect(languageCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            refreshVoices();
            updateWordCount();
            invalidateBuffer();
          });
  connect(voiceCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            if (isZipVoiceSelected()) applyZipVoiceVoiceSelection();
            invalidateBuffer();
            updateControls();
          });
  connect(modelCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            updateEngineUi();
            invalidateBuffer();
          });
  connect(zipVoiceReferenceBrowseButton, &QPushButton::clicked,
          this, &MainWindow::browseZipVoiceReferenceAudio);
  connect(zipVoiceReferenceAudioEdit, &QLineEdit::editingFinished, this, [this]() {
    if (!isZipVoiceSelected() || zipVoiceApplyingSelection) return;
    const QString enteredPath = QDir::cleanPath(zipVoiceReferenceAudioEdit->text().trimmed());
    zipVoiceActiveProfileId.clear();
    zipVoiceCustomAudioPath = enteredPath == QStringLiteral(".") ? QString() : enteredPath;
    zipVoiceApplyingSelection = true;
    zipVoiceReferenceAudioEdit->setText(zipVoiceCustomAudioPath);
    const QSignalBlocker blocker(voiceCombo);
    const int customIndex = voiceCombo->findData(
        QString::fromLatin1(kZipVoiceCustomId), kZipVoiceProfileIdRole);
    if (customIndex >= 0) voiceCombo->setCurrentIndex(customIndex);
    zipVoiceApplyingSelection = false;
    refreshVoices();
    invalidateBuffer();
    saveSettings();
    updateControls();
  });
  connect(zipVoiceProfileManagerButton, &QToolButton::clicked,
          this, &MainWindow::manageZipVoiceProfiles);
  connect(zipVoiceReferenceTextEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
    if (isZipVoiceSelected() && !zipVoiceApplyingSelection) {
      if (!zipVoiceActiveProfileId.isEmpty()) {
        zipVoiceCustomAudioPath = zipVoiceReferenceAudioEdit != nullptr
            ? zipVoiceReferenceAudioEdit->text().trimmed()
            : QString();
        zipVoiceActiveProfileId.clear();
      }
      zipVoiceCustomTranscript = text;
      const QSignalBlocker blocker(voiceCombo);
      const int customIndex = voiceCombo->findData(
          QString::fromLatin1(kZipVoiceCustomId), kZipVoiceProfileIdRole);
      if (customIndex >= 0) voiceCombo->setCurrentIndex(customIndex);
    }
    invalidateBuffer();
    updateControls();
  });
  connect(backendCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) { invalidateBuffer(); });
  connect(threadsCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) { invalidateBuffer(); });
  connect(ttsFontCombo, &QComboBox::currentTextChanged,
          this, [this](const QString &) { applyTtsTextFont(); });
  connect(ttsFontSizeSpin, qOverload<int>(&QSpinBox::valueChanged),
          this, [this](int) { applyTtsTextFont(); });

  connect(speedSlider, &QSlider::valueChanged, this, [this](int value) {
    const QSignalBlocker blocker(speedSpinBox);
    speedSpinBox->setValue(value / 100.0);
    invalidateBuffer();
  });
  connect(speedSpinBox, qOverload<double>(&QDoubleSpinBox::valueChanged),
          this, [this](double value) {
            const QSignalBlocker blocker(speedSlider);
            speedSlider->setValue(static_cast<int>(std::lround(value * 100.0)));
            invalidateBuffer();
          });
  connect(speedDefaultButton, &QPushButton::clicked, this, [this]() {
    speedSpinBox->setValue(1.00);
  });

  connect(speakSpeedSlider, &QSlider::valueChanged, this, [this](int value) {
    stopSpeakPlayback(true);
    const QSignalBlocker blocker(speakSpeedSpinBox);
    speakSpeedSpinBox->setValue(value / 100.0);
    speakAiPcm16.clear();
    speakAiSampleRate = 0;
    if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
    updateSpeakControls();
    saveSettings();
  });
  connect(speakSpeedSpinBox, qOverload<double>(&QDoubleSpinBox::valueChanged),
          this, [this](double value) {
            stopSpeakPlayback(true);
            const QSignalBlocker blocker(speakSpeedSlider);
            speakSpeedSlider->setValue(static_cast<int>(std::lround(value * 100.0)));
            speakAiPcm16.clear();
            speakAiSampleRate = 0;
            if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
            updateSpeakControls();
            saveSettings();
          });
  connect(speakSpeedDefaultButton, &QPushButton::clicked, this, [this]() {
    speakSpeedSpinBox->setValue(1.00);
  });
  connect(speakBackendCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            stopSpeakPlayback(true);
            speakAiPcm16.clear();
            speakAiSampleRate = 0;
            if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
            updateSpeakControls();
            saveSettings();
          });
  connect(speakThreadsCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) {
            stopSpeakPlayback(true);
            speakAiPcm16.clear();
            speakAiSampleRate = 0;
            if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
            updateSpeakControls();
            saveSettings();
          });
  connect(speakMicCombo, qOverload<int>(&QComboBox::currentIndexChanged),
          this, [this](int) { saveSettings(); });

  connect(waveformWidget, &WaveformWidget::seekRequested,
          this, &MainWindow::seekToRatio);

  generationUiTimer = new QTimer(this);
  generationUiTimer->setInterval(150);
  connect(generationUiTimer, &QTimer::timeout,
          this, &MainWindow::updateGenerationUi);

  queueRunUiTimer = new QTimer(this);
  queueRunUiTimer->setInterval(250);
  connect(queueRunUiTimer, &QTimer::timeout, this, [this]() {
    updateTaskProgressTime(false);
  });

  playbackTimer = new QTimer(this);
  playbackTimer->setInterval(50);
  connect(playbackTimer, &QTimer::timeout,
          this, &MainWindow::updatePlaybackPosition);

  refreshResources();
  refreshSpeakMicrophones();
  refreshSpeakVoices();
  loadSettings();
  reloadSpeakBasicLessons();
  updateEngineUi();
  updateSpeakGuide();
  updateSpeakControls();
  updateQueueButtonForTab(tabs->currentIndex());
  updateTaskTabTitle();
  updateQueueEmptyState();
  resetTaskProgress();
  updateWordCount();
  updateAudioUi();
  updateControls();
}

MainWindow::~MainWindow() {
  if (activeCancelFlag) {
    activeCancelFlag->store(true, std::memory_order_relaxed);
  }
  if (activeQueueCancelFlag) {
    activeQueueCancelFlag->store(true, std::memory_order_relaxed);
  }
  if (speakCancelFlag) {
    speakCancelFlag->store(true, std::memory_order_relaxed);
  }
  if (microphoneRecorder != nullptr) {
    microphoneRecorder->stop();
  }
  stopSpeakPlayback(false);
  stopPlayback(false);
  if (watcher.isRunning()) {
    watcher.waitForFinished();
  }
  if (speakWatcher.isRunning()) {
    speakWatcher.waitForFinished();
  }
  if (queueWatcher.isRunning()) {
    queueWatcher.waitForFinished();
  }
}

void MainWindow::closeEvent(QCloseEvent *event) {
  saveSettings();
  QMainWindow::closeEvent(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event) {
  if (watched == speakMicCombo && event != nullptr && event->type() == QEvent::MouseButtonPress) {
    const auto *mouse = static_cast<QMouseEvent *>(event);
    if (mouse->button() == Qt::LeftButton) {
      // Do not consume the click: refresh first, then let QComboBox open the
      // popup normally using the current device list.
      refreshSpeakMicrophones();
    }
  }

  if (watched == textEdit && event != nullptr && event->type() == QEvent::Wheel) {
    auto *wheel = static_cast<QWheelEvent *>(event);
    if (wheel->modifiers().testFlag(Qt::ControlModifier)) {
      const int delta = wheel->angleDelta().y();
      if (delta != 0 && ttsFontSizeSpin != nullptr) {
        const int step = delta > 0 ? 1 : -1;
        ttsFontSizeSpin->setValue(
            std::clamp(ttsFontSizeSpin->value() + step,
                       ttsFontSizeSpin->minimum(),
                       ttsFontSizeSpin->maximum()));
      }
      event->accept();
      return true;
    }
  }
  return QMainWindow::eventFilter(watched, event);
}

QString MainWindow::findResourcesDirectory() const {
  const QString appDir = QApplication::applicationDirPath();
  const QStringList candidates = {
      QDir(appDir).filePath("resources"),
      QDir(appDir).filePath("../../resources"),
      QDir::current().filePath("resources")};

  for (const QString &path : candidates) {
    const QDir dir(QDir::cleanPath(path));
    if (dir.exists()) {
      return dir.absolutePath();
    }
  }

  return QDir(appDir).filePath("resources");
}

QString MainWindow::findModelsDirectory() const {
  return QDir(findResourcesDirectory()).filePath("models");
}

QString MainWindow::findVoicesDirectory() const {
  const QDir models(findModelsDirectory());
  const QString voicesPath = models.filePath("voices");
  if (QDir(voicesPath).exists()) {
    return voicesPath;
  }
  return models.absolutePath();
}

QString MainWindow::findChinesePhonemizerPython() const {
  return QDir(findResourcesDirectory()).filePath("phonemizer/python/python.exe");
}

QString MainWindow::findChinesePhonemizerScript() const {
  return QDir(findResourcesDirectory()).filePath("phonemizer/zh_phonemize.py");
}

QString MainWindow::findJapanesePhonemizerScript() const {
  const QString appDir = QApplication::applicationDirPath();
  const QStringList candidates = {
      QDir(findResourcesDirectory()).filePath("phonemizer/ja_phonemize.py"),
      QDir(appDir).filePath("../../resources/phonemizer/ja_phonemize.py"),
      QDir::current().filePath("resources/phonemizer/ja_phonemize.py")};
  for (const QString &path : candidates) {
    const QFileInfo info(QDir::cleanPath(path));
    if (info.exists() && info.isFile()) return info.absoluteFilePath();
  }
  return candidates.constFirst();
}

QString MainWindow::findJapanesePhonemizerPython() const {
  const QFileInfo scriptInfo(findJapanesePhonemizerScript());
  return QDir(scriptInfo.absolutePath()).filePath("python/python.exe");
}

QString MainWindow::findZipVoiceRuntime() const {
  return QDir(findResourcesDirectory())
      .filePath("sherpa-onnx/bin/sherpa-onnx-offline-tts.exe");
}

QString MainWindow::findZipVoiceModelDirectory() const {
  return QDir(findResourcesDirectory()).filePath("models/zipvoice");
}

QString MainWindow::findZipVoiceVocoder() const {
  return QDir(findZipVoiceModelDirectory()).filePath("vocos_24khz.onnx");
}

QString MainWindow::findKittenPython() const {
  return QDir(findResourcesDirectory()).filePath("kitten/python/python.exe");
}

QString MainWindow::findKittenWorkerScript() const {
  return QDir(findResourcesDirectory()).filePath("kitten/kitten_tts_worker.py");
}

QString MainWindow::findKittenModelCacheDirectory() const {
  return QDir(findResourcesDirectory()).filePath("kitten/models");
}

QString MainWindow::findPiperPython() const {
  return QDir(findResourcesDirectory()).filePath("piper/python/python.exe");
}

QString MainWindow::findPiperWorkerScript() const {
  return QDir(findResourcesDirectory()).filePath("piper/piper_tts_worker.py");
}

QString MainWindow::findPiperVoicesDirectory() const {
  return QDir(findResourcesDirectory()).filePath("piper/voices");
}

QString MainWindow::currentEngine() const {
  const QString value = modelCombo->currentData(Qt::UserRole + 1).toString();
  return value.isEmpty() ? QStringLiteral("kokoro") : value;
}

bool MainWindow::isZipVoiceSelected() const {
  return currentEngine() == QStringLiteral("zipvoice");
}

bool MainWindow::isKittenSelected() const {
  return currentEngine() == QStringLiteral("kitten");
}

bool MainWindow::isPiperSelected() const {
  return currentEngine() == QStringLiteral("piper");
}

QString MainWindow::currentKittenModelId() const {
  return isKittenSelected()
      ? modelCombo->currentData(Qt::UserRole + 2).toString()
      : QString();
}

QString MainWindow::currentLanguageCode() const {
  return languageCombo->currentData().toString();
}

QString MainWindow::currentModelPath() const {
  return modelCombo->currentData(Qt::UserRole).toString();
}

QString MainWindow::currentVoicePath() const {
  if (isZipVoiceSelected()) {
    const QString selectedId = voiceCombo != nullptr
        ? voiceCombo->currentData(kZipVoiceProfileIdRole).toString()
        : QString();
    if (!selectedId.isEmpty() && selectedId != QString::fromLatin1(kZipVoiceCustomId)) {
      return voiceCombo->currentData(kZipVoiceProfileAudioRole).toString().trimmed();
    }
    return zipVoiceReferenceAudioEdit != nullptr
        ? zipVoiceReferenceAudioEdit->text().trimmed()
        : QString();
  }
  return voiceCombo->currentData(Qt::UserRole).toString();
}

QString MainWindow::currentZipVoiceReferenceText() const {
  if (!isZipVoiceSelected()) return QString();
  const QString selectedId = voiceCombo != nullptr
      ? voiceCombo->currentData(kZipVoiceProfileIdRole).toString()
      : QString();
  if (!selectedId.isEmpty() && selectedId != QString::fromLatin1(kZipVoiceCustomId)) {
    return voiceCombo->currentData(kZipVoiceProfileTranscriptRole).toString().trimmed();
  }
  return zipVoiceReferenceTextEdit != nullptr
      ? zipVoiceReferenceTextEdit->text().trimmed()
      : QString();
}

QString MainWindow::currentVoiceId() const {
  if (isZipVoiceSelected()) {
    const QString id = voiceCombo != nullptr
        ? voiceCombo->currentData(kZipVoiceProfileIdRole).toString()
        : QString();
    return id.isEmpty() ? QString::fromLatin1(kZipVoiceCustomId) : id;
  }
  return voiceCombo->currentData(Qt::UserRole + 1).toString();
}

int MainWindow::currentThreadCount() const {
  return threadsCombo->currentData().toInt();
}

QString MainWindow::currentSingleAudioCodec() const {
  return singleCodecCombo != nullptr
      ? singleCodecCombo->currentData().toString().toLower()
      : QStringLiteral("mp3");
}

int MainWindow::currentSingleAudioBitrate() const {
  return singleBitrateCombo != nullptr
      ? singleBitrateCombo->currentData().toInt()
      : 192;
}

QString MainWindow::currentQueueAudioCodec() const {
  return queueCodecCombo != nullptr
      ? queueCodecCombo->currentData().toString().toLower()
      : QStringLiteral("mp3");
}

int MainWindow::currentQueueAudioBitrate() const {
  return queueBitrateCombo != nullptr
      ? queueBitrateCombo->currentData().toInt()
      : 192;
}

QString MainWindow::defaultQueueOutputFolder() const {
  QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
  if (desktop.trimmed().isEmpty()) {
    desktop = QDir::homePath();
  }
  return QDir(desktop).filePath("FlyingWaves");
}

QString MainWindow::queueFileBaseName(const QString &text) const {
  const QString simplified = text.simplified();
  if (simplified.isEmpty()) return QStringLiteral("audio");

  const QStringList words = simplified.split(' ', Qt::SkipEmptyParts);
  QStringList firstWords;
  for (int i = 0; i < words.size() && i < 5; ++i) {
    firstWords.append(words.at(i));
  }

  QString base = firstWords.join(' ').trimmed();
  if (base.isEmpty()) base = simplified.left(48).trimmed();

  base.replace(QRegularExpression(QStringLiteral(R"([<>:"/\\|?*\x00-\x1F])")), "_");
  base.replace(QRegularExpression(QStringLiteral(R"(\s+)")), " ");
  while (base.endsWith('.') || base.endsWith(' ')) base.chop(1);
  if (base.size() > 72) base = base.left(72).trimmed();
  if (base.isEmpty()) base = QStringLiteral("audio");
  return base;
}

QString MainWindow::queueFileName(int sequence,
                                  const QString &text,
                                  const QString &codec) const {
  QString extension = QStringLiteral("mp3");
  if (codec.compare("m4a", Qt::CaseInsensitive) == 0) {
    extension = QStringLiteral("m4a");
  } else if (codec.compare("wav", Qt::CaseInsensitive) == 0) {
    extension = QStringLiteral("wav");
  }
  return QString("%1_%2.%3")
      .arg(sequence, 4, 10, QChar('0'))
      .arg(queueFileBaseName(text))
      .arg(extension);
}

int MainWindow::nextQueueSequence() const {
  const QString folder = queueOutputFolderEdit != nullptr
      ? queueOutputFolderEdit->text().trimmed()
      : defaultQueueOutputFolder();

  int maxSequence = 0;
  const QDir dir(folder);
  if (dir.exists()) {
    const QStringList files = dir.entryList(QDir::Files | QDir::NoDotAndDotDot);
    static const QRegularExpression prefixPattern(QStringLiteral(R"(^(\d{4,})_)"));
    for (const QString &name : files) {
      const QRegularExpressionMatch match = prefixPattern.match(name);
      if (!match.hasMatch()) continue;
      bool ok = false;
      const int value = match.captured(1).toInt(&ok);
      if (ok) maxSequence = std::max(maxSequence, value);
    }
  }

  // Reserve numbers already visible in this in-memory queue, but do not keep
  // any persistent counter. Empty folder + empty queue always starts at 0001.
  for (auto it = queueTasks.constBegin(); it != queueTasks.constEnd(); ++it) {
    maxSequence = std::max(maxSequence, it->sequence);
  }
  return maxSequence + 1;
}

void MainWindow::resequencePendingQueueTasks() {
  if (queueListWidget == nullptr) return;

  QString folder = queueOutputFolderEdit != nullptr
      ? queueOutputFolderEdit->text().trimmed()
      : QString();
  if (folder.isEmpty()) folder = defaultQueueOutputFolder();

  int sequence = 0;
  const QDir dir(folder);
  if (dir.exists()) {
    const QStringList files = dir.entryList(QDir::Files | QDir::NoDotAndDotDot);
    static const QRegularExpression prefixPattern(QStringLiteral(R"(^(\d{4,})_)"));
    for (const QString &name : files) {
      const QRegularExpressionMatch match = prefixPattern.match(name);
      if (!match.hasMatch()) continue;
      bool ok = false;
      const int value = match.captured(1).toInt(&ok);
      if (ok) sequence = std::max(sequence, value);
    }
  }

  for (int row = 0; row < queueListWidget->count(); ++row) {
    QListWidgetItem *item = queueListWidget->item(row);
    if (item == nullptr) continue;
    const quint64 id = item->data(Qt::UserRole).toULongLong();
    auto it = queueTasks.find(id);
    if (it == queueTasks.end() || it->state != QueueTaskState::Pending) continue;
    it->sequence = ++sequence;
    refreshQueueItem(id);
  }
}

QStringList MainWindow::voicePrefixesForLanguage(const QString &languageCode) {
  if (languageCode == "en-us") return {"af_", "am_"};
  if (languageCode == "en-gb") return {"bf_", "bm_"};
  if (languageCode == "es") return {"ef_", "em_"};
  if (languageCode == "fr-fr") return {"ff_", "fm_"};
  if (languageCode == "hi") return {"hf_", "hm_"};
  if (languageCode == "it") return {"if_", "im_"};
  if (languageCode == "ja") return {"jf_", "jm_"};
  if (languageCode == "pt-br") return {"pf_", "pm_"};
  if (languageCode == "zh") return {"zf_", "zm_"};
  return {};
}

QString MainWindow::voiceDisplayName(const QString &voiceId,
                                     const QString &languageCode) {
  Q_UNUSED(languageCode);

  static const QHash<QString, QString> prefixDecorations = {
      {"af_", "🌸 "}, {"am_", "⚽ "},
      {"bf_", "🌷 "}, {"bm_", "🚀 "},
      {"jf_", "💐 "}, {"jm_", "🍌 "},
      {"zf_", "🌻 "}, {"zm_", "🍌 "},
      {"ef_", "🌼 "}, {"em_", "🥕 "},
      {"ff_", "🌷 "},
      {"hf_", "🌼 "}, {"hm_", "🥕 "},
      {"if_", "🌼 "}, {"im_", "🥕 "},
      {"pf_", "🌼 "}, {"pm_", "🥕 "}};

  static const QHash<QString, QString> specialDisplayNames = {
      {"af_heart", "🌸 Heart 🍒"},
      {"af_bella", "🌸 Bella 🍓"},
      {"af_nicole", "🌸 Nicole 🎧"},
      {"af_sarah", "🌸 Sarah"},
      {"af_sky", "🌸 Sky"},
      {"af_river", "🌸 River 🍏"},
      {"af_nova", "🌸 Nova 🍏"},
      {"af_alloy", "🌸 Alloy 🍏"},
      {"am_eric", "⚽ Eric 🍋"},
      {"am_liam", "⚽ Liam 🍋"},
      {"am_onyx", "⚽ Onyx 🍋"},
      {"bf_isabella", "🌷 Isabella 🍒"},
      {"zf_xiaoyi", "🌻 Xiaoyi 🍭"},
      {"zf_xiaoni", "🌻 Xiaoni 四川"},
      {"zm_yunjian", "🍌 Yunjian 🐼"}};

  const QString special = specialDisplayNames.value(voiceId);
  if (!special.isEmpty()) {
    return special;
  }

  QString decoration;
  for (auto it = prefixDecorations.constBegin(); it != prefixDecorations.constEnd(); ++it) {
    if (voiceId.startsWith(it.key())) {
      decoration = it.value();
      break;
    }
  }

  const int underscore = voiceId.indexOf('_');
  QString displayName = underscore >= 0 ? voiceId.mid(underscore + 1) : voiceId;
  if (!displayName.isEmpty()) {
    displayName[0] = displayName.at(0).toUpper();
  }

  return decoration + displayName;
}

QStringList MainWindow::voiceOrderForLanguage(const QString &languageCode) {
  // User-defined display order from the FlyingWaves rename/order list.
  if (languageCode == "en-us") {
    return {
        "af_heart", "af_bella", "af_nicole", "af_aoede", "af_kore",
        "af_sarah", "af_sky", "af_jessica", "af_river", "af_nova",
        "af_alloy", "am_fenrir", "am_michael", "am_puck", "am_echo",
        "am_adam", "am_santa", "am_eric", "am_liam", "am_onyx"};
  }
  if (languageCode == "en-gb") {
    return {
        "bf_isabella", "bf_alice", "bf_lily", "bf_emma",
        "bm_fable", "bm_george", "bm_lewis", "bm_daniel"};
  }
  if (languageCode == "zh") {
    return {
        "zf_xiaobei", "zf_xiaoxiao", "zf_xiaoyi", "zf_xiaoni",
        "zm_yunyang", "zm_yunjian", "zm_yunxia"};
  }
  if (languageCode == "ja") {
    return {
        // Female: C+, C, C, C-; Male: C-
        "jf_alpha", "jf_gongitsune", "jf_tebukuro", "jf_nezumi",
        "jm_kumo"};
  }
  if (languageCode == "hi") {
    return {"hf_alpha", "hf_beta", "hm_omega", "hm_psi"};
  }
  if (languageCode == "es") {
    return {"ef_dora", "em_santa", "em_alex"};
  }
  if (languageCode == "fr-fr") {
    return {"ff_siwis"};
  }
  if (languageCode == "it") {
    return {"if_sara", "im_nicola"};
  }
  if (languageCode == "pt-br") {
    return {"pf_dora", "pm_alex", "pm_santa"};
  }
  return {};
}

void MainWindow::refreshResources() {
  refreshModels();
  refreshVoices();
  refreshSpeakVoices();
  refreshSpeakMicrophones();
  invalidateBuffer();

  if (modelCombo->count() == 0) {
    statusLabel->setText("No TTS model found. Run 1_dependencies.bat.");
  } else if (!isZipVoiceSelected() && !isKittenSelected() && !isPiperSelected() &&
             voiceCombo->count() == 0) {
    statusLabel->setText("No voice found for the selected language.");
  } else if (!isZipVoiceSelected() && !isKittenSelected() && !isPiperSelected() &&
             currentLanguageCode() == "zh" &&
             (!QFileInfo::exists(findChinesePhonemizerPython()) ||
              !QFileInfo::exists(findChinesePhonemizerScript()))) {
    statusLabel->setText("Chinese frontend is missing. Run 1_dependencies.bat.");
  } else {
    statusLabel->setText("Ready.");
  }

  updateControls();
}

void MainWindow::refreshModels() {
  const QString previousName = modelCombo->currentText();
  const QSignalBlocker blocker(modelCombo);
  modelCombo->clear();

  const QDir models(findModelsDirectory());
  const QString f16 = models.filePath("kokoro-82m-f16.gguf");
  const QString q8 = models.filePath("kokoro-82m-q8_0.gguf");

  if (QFileInfo::exists(f16)) {
    modelCombo->addItem("Kokoro F16", f16);
    modelCombo->setItemData(modelCombo->count() - 1, "kokoro", Qt::UserRole + 1);
  }
  if (QFileInfo::exists(q8)) {
    modelCombo->addItem("Kokoro F8", q8);
    modelCombo->setItemData(modelCombo->count() - 1, "kokoro", Qt::UserRole + 1);
  }

  const bool piperRuntimeReady = QFileInfo::exists(findPiperPython()) &&
                                 QFileInfo::exists(findPiperWorkerScript()) &&
                                 QDir(findPiperVoicesDirectory()).exists();
  // Piper availability is determined by the runtime itself, not by requiring
  // every optional/configured voice file to be present. A missing or newly
  // replaced voice must not make the entire Piper engine disappear from the
  // Model list. refreshVoices()/request validation handles per-voice absence.
  if (piperRuntimeReady) {
    modelCombo->addItem("Piper", findPiperWorkerScript());
    modelCombo->setItemData(modelCombo->count() - 1, "piper", Qt::UserRole + 1);
  }

  const QString zipDir = findZipVoiceModelDirectory();
  const bool zipReady = QFileInfo::exists(findZipVoiceRuntime()) &&
                        QFileInfo::exists(QDir(zipDir).filePath("encoder.int8.onnx")) &&
                        QFileInfo::exists(QDir(zipDir).filePath("decoder.int8.onnx")) &&
                        QFileInfo::exists(QDir(zipDir).filePath("tokens.txt")) &&
                        QFileInfo::exists(QDir(zipDir).filePath("lexicon.txt")) &&
                        QDir(QDir(zipDir).filePath("espeak-ng-data")).exists() &&
                        QFileInfo::exists(findZipVoiceVocoder());
  if (zipReady) {
    modelCombo->addItem("ZipVoice INT8", zipDir);
    modelCombo->setItemData(modelCombo->count() - 1, "zipvoice", Qt::UserRole + 1);
  }

  const QString kittenCache = findKittenModelCacheDirectory();
  const bool kittenRuntimeReady = QFileInfo::exists(findKittenPython()) &&
                                  QFileInfo::exists(findKittenWorkerScript()) &&
                                  QDir(kittenCache).exists();
  struct KittenModelItem {
    const char *displayName;
    const char *repoId;
    const char *markerName;
  };
  const KittenModelItem kittenModels[] = {
      {"Kitten Mini 80M", "KittenML/kitten-tts-mini-0.8",
       "kitten-tts-mini-0.8.ready"},
      {"Kitten Micro 40M", "KittenML/kitten-tts-micro-0.8",
       "kitten-tts-micro-0.8.ready"},
      {"Kitten Nano 15M", "KittenML/kitten-tts-nano-0.8-fp32",
       "kitten-tts-nano-0.8-fp32.ready"}};
  if (kittenRuntimeReady) {
    for (const KittenModelItem &item : kittenModels) {
      const QString marker = QDir(kittenCache).filePath(QString::fromLatin1(item.markerName));
      if (!QFileInfo::exists(marker)) continue;
      modelCombo->addItem(QString::fromLatin1(item.displayName), marker);
      const int row = modelCombo->count() - 1;
      modelCombo->setItemData(row, "kitten", Qt::UserRole + 1);
      modelCombo->setItemData(row, QString::fromLatin1(item.repoId), Qt::UserRole + 2);
    }
  }

  int index = modelCombo->findText(previousName);
  if (index < 0 && modelCombo->count() > 0) index = 0;
  if (index >= 0) modelCombo->setCurrentIndex(index);
}

void MainWindow::refreshLanguageChoices() {
  const QString previous = currentLanguageCode();
  const QSignalBlocker blocker(languageCombo);
  languageCombo->clear();

  if (isPiperSelected()) {
    QSet<QString> added;
    for (const PiperVoiceSpec &voice : kPiperVoices) {
      const QString code = QString::fromLatin1(voice.languageCode);
      if (added.contains(code)) continue;
      languageCombo->addItem(QString::fromUtf8(voice.languageDisplay), code);
      added.insert(code);
    }
  } else if (isZipVoiceSelected()) {
    languageCombo->addItem("English (US)", "en-us");
    languageCombo->addItem("English (UK)", "en-gb");
    languageCombo->addItem("中文 (Chinese)", "zh");
  } else if (isKittenSelected()) {
    languageCombo->addItem("English (US)", "en-us");
  } else {
    languageCombo->addItem("English (US)", "en-us");
    languageCombo->addItem("English (UK)", "en-gb");
    languageCombo->addItem("中文 (Chinese)", "zh");
    languageCombo->addItem("日本語 (Japanese)", "ja");
    languageCombo->addItem("हिन्दी (Hindi)", "hi");
    languageCombo->addItem("Español (Spanish)", "es");
    languageCombo->addItem("Português (Portuguese)", "pt-br");
    languageCombo->addItem("Italiano (Italian)", "it");
    languageCombo->addItem("Français (French)", "fr-fr");
  }

  int index = languageCombo->findData(previous);
  if (index < 0 && languageCombo->count() > 0) index = 0;
  if (index >= 0) languageCombo->setCurrentIndex(index);
}

void MainWindow::refreshVoices() {
  if (isZipVoiceSelected()) {
    const QSignalBlocker blocker(voiceCombo);
    voiceCombo->clear();
    voiceCombo->addItem(QStringLiteral("Custom Voice 🎤"));
    voiceCombo->setItemData(0, QString::fromLatin1(kZipVoiceCustomId),
                            kZipVoiceProfileIdRole);

    const QString language = currentLanguageCode();
    const QVector<ZipVoiceProfile> profiles = loadZipVoiceProfiles();
    for (const ZipVoiceProfile &profile : profiles) {
      if (profile.languageCode != language) continue;
      // The manager shows the profile language; the normal Voice selector
      // intentionally shows only the user-assigned voice name.
      voiceCombo->addItem(profile.name);
      const int row = voiceCombo->count() - 1;
      voiceCombo->setItemData(row, profile.id, kZipVoiceProfileIdRole);
      voiceCombo->setItemData(row, profile.audioPath, kZipVoiceProfileAudioRole);
      voiceCombo->setItemData(row, profile.transcript,
                              kZipVoiceProfileTranscriptRole);
      voiceCombo->setItemData(row, profile.languageCode,
                              kZipVoiceProfileLanguageRole);
    }

    int index = -1;
    if (!zipVoiceActiveProfileId.isEmpty()) {
      index = voiceCombo->findData(zipVoiceActiveProfileId,
                                   kZipVoiceProfileIdRole);
    }
    if (index < 0) {
      zipVoiceActiveProfileId.clear();
      index = 0;
    }
    voiceCombo->setCurrentIndex(index);
    applyZipVoiceVoiceSelection();
    languageCountLabel->setText(currentLanguageCode() == "zh"
                                    ? QStringLiteral("Chinese Voice Cloning")
                                    : QStringLiteral("English Voice Cloning"));
    return;
  }

  if (isPiperSelected()) {
    const QString previousVoice = currentVoiceId();
    const QString language = currentLanguageCode();
    const QDir voicesDir(findPiperVoicesDirectory());
    const QSignalBlocker blocker(voiceCombo);
    voiceCombo->clear();
    int totalAvailable = 0;
    for (const PiperVoiceSpec &voice : kPiperVoices) {
      const QString model = voicesDir.filePath(
          QString::fromLatin1(voice.id) + QStringLiteral(".onnx"));
      if (!QFileInfo::exists(model) || !QFileInfo::exists(model + ".json")) continue;
      ++totalAvailable;
      if (language != QString::fromLatin1(voice.languageCode)) continue;
      voiceCombo->addItem(QString::fromUtf8(voice.voiceDisplay));
      const int row = voiceCombo->count() - 1;
      voiceCombo->setItemData(row, model, Qt::UserRole);
      voiceCombo->setItemData(row, QString::fromLatin1(voice.id), Qt::UserRole + 1);
    }
    int index = voiceCombo->findData(previousVoice, Qt::UserRole + 1);
    if (index < 0 && voiceCombo->count() > 0) index = 0;
    if (index >= 0) voiceCombo->setCurrentIndex(index);
    languageCountLabel->setText(
        QString("%1 Languages | %2 Voices")
            .arg(languageCombo->count())
            .arg(totalAvailable));
    return;
  }

  if (isKittenSelected()) {
    const QString previousVoice = currentVoiceId();
    struct KittenVoiceItem {
      const char *id;
      const char *displayName;
    };
    // Kitten aliases 2-f/3-f/4-f/5-f are female and 2-m/3-m/4-m/5-m
    // are male. Keep the official series order within each group and use the
    // same English Kokoro emoji prefixes: flower=female, football=male.
    const KittenVoiceItem voices[] = {
        {"Bella", "🌸 Bella 🍒"},
        {"Rosie", "🌸 Rosie 🍉"},
        {"Kiki", "🌸 Kiki 🍭"},
        {"Luna", "🌸 Luna"},
        {"Jasper", "⚽ Jasper"},
        {"Bruno", "⚽ Bruno"},
        {"Hugo", "⚽ Hugo"},
        {"Leo", "⚽ Leo"}};
    const QSignalBlocker blocker(voiceCombo);
    voiceCombo->clear();
    for (const KittenVoiceItem &voice : voices) {
      voiceCombo->addItem(QString::fromUtf8(voice.displayName));
      const int row = voiceCombo->count() - 1;
      voiceCombo->setItemData(row, QString::fromLatin1(voice.id), Qt::UserRole + 1);
    }
    int index = voiceCombo->findData(previousVoice, Qt::UserRole + 1);
    if (index < 0) index = 0;
    voiceCombo->setCurrentIndex(index);
    languageCountLabel->setText("English (US) | 8 Voices");
    return;
  }

  struct VoiceItem {
    QString display;
    QString path;
    QString id;
  };

  const QString previousId = currentVoiceId();
  const QString language = currentLanguageCode();
  const QStringList prefixes = voicePrefixesForLanguage(language);
  const QStringList preferredOrder = voiceOrderForLanguage(language);

  QHash<QString, QString> availableVoices;
  const QStringList directories = {findVoicesDirectory(), findModelsDirectory()};
  for (const QString &directoryPath : directories) {
    const QDir directory(directoryPath);
    if (!directory.exists()) continue;

    const QStringList files = directory.entryList(
        {"kokoro-voice-*.gguf"}, QDir::Files, QDir::Name);
    for (const QString &file : files) {
      QString voiceId = file;
      voiceId.remove("kokoro-voice-");
      if (voiceId.endsWith(".gguf", Qt::CaseInsensitive)) voiceId.chop(5);
      if (!availableVoices.contains(voiceId)) {
        availableVoices.insert(voiceId, directory.filePath(file));
      }
    }
  }

  // Keep the first five languages fixed. Rank the remaining languages by
  // installed voice count, highest first; one-voice languages naturally fall last.
  const QString selectedLanguage = language;
  struct LanguageItem {
    QString text;
    QString code;
    int count = 0;
    int tieOrder = 0;
  };
  const QStringList fixedLanguageCodes = {"en-us", "en-gb", "zh", "ja", "hi"};
  const QStringList rankedLanguageCodes = {"es", "pt-br", "it", "fr-fr"};
  QHash<QString, QString> languageTextByCode;
  for (int i = 0; i < languageCombo->count(); ++i) {
    languageTextByCode.insert(languageCombo->itemData(i).toString(), languageCombo->itemText(i));
  }
  std::vector<LanguageItem> rankedLanguages;
  for (int i = 0; i < rankedLanguageCodes.size(); ++i) {
    const QString code = rankedLanguageCodes.at(i);
    const QStringList codePrefixes = voicePrefixesForLanguage(code);
    int count = 0;
    for (auto it = availableVoices.constBegin(); it != availableVoices.constEnd(); ++it) {
      for (const QString &prefix : codePrefixes) {
        if (it.key().startsWith(prefix)) {
          ++count;
          break;
        }
      }
    }
    rankedLanguages.push_back({languageTextByCode.value(code), code, count, i});
  }
  std::stable_sort(rankedLanguages.begin(), rankedLanguages.end(),
                   [](const LanguageItem &a, const LanguageItem &b) {
    if (a.count != b.count) return a.count > b.count;
    return a.tieOrder < b.tieOrder;
  });
  {
    const QSignalBlocker languageBlocker(languageCombo);
    languageCombo->clear();
    for (const QString &code : fixedLanguageCodes) {
      languageCombo->addItem(languageTextByCode.value(code), code);
    }
    for (const LanguageItem &item : rankedLanguages) {
      languageCombo->addItem(item.text, item.code);
    }
    int selectedIndex = languageCombo->findData(selectedLanguage);
    if (selectedIndex < 0) selectedIndex = 0;
    languageCombo->setCurrentIndex(selectedIndex);
  }

  auto matchesLanguage = [&prefixes](const QString &voiceId) {
    for (const QString &prefix : prefixes) {
      if (voiceId.startsWith(prefix)) return true;
    }
    return false;
  };

  std::vector<VoiceItem> items;
  QSet<QString> added;
  for (const QString &voiceId : preferredOrder) {
    if (!availableVoices.contains(voiceId)) continue;
    items.push_back({voiceDisplayName(voiceId, language),
                     availableVoices.value(voiceId),
                     voiceId});
    added.insert(voiceId);
  }

  QStringList extras;
  for (auto it = availableVoices.constBegin(); it != availableVoices.constEnd(); ++it) {
    if (matchesLanguage(it.key()) && !added.contains(it.key())) {
      extras.append(it.key());
    }
  }
  std::sort(extras.begin(), extras.end(), [](const QString &a, const QString &b) {
    return QString::localeAwareCompare(a, b) < 0;
  });
  for (const QString &voiceId : extras) {
    items.push_back({voiceDisplayName(voiceId, language),
                     availableVoices.value(voiceId),
                     voiceId});
  }

  const QSignalBlocker blocker(voiceCombo);
  voiceCombo->clear();
  for (const VoiceItem &item : items) {
    voiceCombo->addItem(item.display);
    const int row = voiceCombo->count() - 1;
    voiceCombo->setItemData(row, item.path, Qt::UserRole);
    voiceCombo->setItemData(row, item.id, Qt::UserRole + 1);
  }

  int index = -1;
  if (!previousId.isEmpty()) {
    index = voiceCombo->findData(previousId, Qt::UserRole + 1);
  }
  if (index < 0 && language == "en-us") {
    index = voiceCombo->findData("af_bella", Qt::UserRole + 1);
  }
  if (index < 0 && voiceCombo->count() > 0) index = 0;
  if (index >= 0) voiceCombo->setCurrentIndex(index);

  languageCountLabel->setText(
      QString("%1 Languages: %2/%3 Voices")
          .arg(languageCombo->count())
          .arg(voiceCombo->count())
          .arg(availableVoices.size()));
}


void MainWindow::refreshSpeakVoices() {
  if (speakVoiceCombo == nullptr || speakAccentCombo == nullptr) return;

  const QString previousKey = speakVoiceCombo->currentData(kSpeakKeyRole).toString();
  const QString language = currentSpeakAccentCode();
  QString languageDisplay = QStringLiteral("English (US)");
  if (language == QStringLiteral("en-gb")) languageDisplay = QStringLiteral("English (UK)");
  else if (language == QStringLiteral("zh")) languageDisplay = QStringLiteral("Mandarin Chinese");
  else if (language == QStringLiteral("ja")) languageDisplay = QStringLiteral("Japanese");
  else if (language == QStringLiteral("es")) languageDisplay = QStringLiteral("Spanish");
  else if (language == QStringLiteral("vi_VN")) languageDisplay = QStringLiteral("Vietnamese");

  const QSignalBlocker blocker(speakVoiceCombo);
  speakVoiceCombo->clear();

  auto addVoice = [this, &languageDisplay](const QString &display,
                                           const QString &voicePath,
                                           const QString &voiceId,
                                           const QString &engine,
                                           const QString &modelPath,
                                           const QString &modelId,
                                           const QString &languageCode,
                                           const QString &tooltip) {
    speakVoiceCombo->addItem(QStringLiteral("%1 — %2").arg(languageDisplay, display));
    const int row = speakVoiceCombo->count() - 1;
    speakVoiceCombo->setItemData(row, voicePath, kSpeakVoicePathRole);
    speakVoiceCombo->setItemData(row, voiceId, kSpeakVoiceIdRole);
    speakVoiceCombo->setItemData(row, engine, kSpeakEngineRole);
    speakVoiceCombo->setItemData(row, modelPath, kSpeakModelPathRole);
    speakVoiceCombo->setItemData(row, modelId, kSpeakModelIdRole);
    speakVoiceCombo->setItemData(row, languageCode, kSpeakLanguageRole);
    speakVoiceCombo->setItemData(row, engine + QStringLiteral("|") + voiceId, kSpeakKeyRole);
    if (!tooltip.isEmpty()) speakVoiceCombo->setItemData(row, tooltip, Qt::ToolTipRole);
  };

  const QDir models(findModelsDirectory());
  QString kokoroModel = models.filePath(QStringLiteral("kokoro-82m-f16.gguf"));
  QString kokoroModelName = QStringLiteral("Kokoro F16");
  if (!QFileInfo::exists(kokoroModel)) {
    kokoroModel = models.filePath(QStringLiteral("kokoro-82m-q8_0.gguf"));
    kokoroModelName = QStringLiteral("Kokoro F8");
  }

  if (QFileInfo::exists(kokoroModel)) {
    QHash<QString, QString> availableVoices;
    const QStringList directories = {findVoicesDirectory(), findModelsDirectory()};
    for (const QString &directoryPath : directories) {
      const QDir directory(directoryPath);
      if (!directory.exists()) continue;
      const QStringList files = directory.entryList(
          {QStringLiteral("kokoro-voice-*.gguf")}, QDir::Files, QDir::Name);
      for (const QString &file : files) {
        QString id = file;
        id.remove(QStringLiteral("kokoro-voice-"));
        if (id.endsWith(QStringLiteral(".gguf"), Qt::CaseInsensitive)) id.chop(5);
        if (!availableVoices.contains(id)) availableVoices.insert(id, directory.filePath(file));
      }
    }

    const QStringList prefixes = voicePrefixesForLanguage(language);
    const QStringList preferred = voiceOrderForLanguage(language);
    QSet<QString> added;
    for (const QString &id : preferred) {
      if (!availableVoices.contains(id)) continue;
      addVoice(voiceDisplayName(id, language),
               availableVoices.value(id),
               id,
               QStringLiteral("kokoro"),
               kokoroModel,
               QString(),
               language,
               kokoroModelName);
      added.insert(id);
    }

    QStringList extras;
    for (auto it = availableVoices.constBegin(); it != availableVoices.constEnd(); ++it) {
      if (added.contains(it.key())) continue;
      bool matches = false;
      for (const QString &prefix : prefixes) {
        if (it.key().startsWith(prefix)) {
          matches = true;
          break;
        }
      }
      if (matches) extras.append(it.key());
    }
    std::sort(extras.begin(), extras.end(), [](const QString &a, const QString &b) {
      return QString::localeAwareCompare(a, b) < 0;
    });
    for (const QString &id : extras) {
      addVoice(voiceDisplayName(id, language),
               availableVoices.value(id),
               id,
               QStringLiteral("kokoro"),
               kokoroModel,
               QString(),
               language,
               kokoroModelName);
    }
  }

  if (language == QStringLiteral("vi_VN") &&
      QFileInfo::exists(findPiperPython()) &&
      QFileInfo::exists(findPiperWorkerScript()) &&
      QDir(findPiperVoicesDirectory()).exists()) {
    const QDir voicesDir(findPiperVoicesDirectory());
    for (const PiperVoiceSpec &voice : kPiperVoices) {
      if (QString::fromLatin1(voice.languageCode) != language) continue;
      const QString voiceId = QString::fromLatin1(voice.id);
      const QString voicePath = voicesDir.filePath(voiceId + QStringLiteral(".onnx"));
      if (!QFileInfo::exists(voicePath) || !QFileInfo::exists(voicePath + QStringLiteral(".json"))) {
        continue;
      }
      addVoice(QString::fromUtf8(voice.voiceDisplay),
               voicePath,
               voiceId,
               QStringLiteral("piper"),
               QString(),
               QString(),
               language,
               QStringLiteral("Piper"));
    }
  }

  if (language == QStringLiteral("en-us") &&
      QFileInfo::exists(findKittenPython()) &&
      QFileInfo::exists(findKittenWorkerScript()) &&
      QDir(findKittenModelCacheDirectory()).exists()) {
    struct KittenModelChoice {
      const char *display;
      const char *id;
      const char *marker;
    };
    const KittenModelChoice models[] = {
        {"Kitten Mini 80M", "KittenML/kitten-tts-mini-0.8", "kitten-tts-mini-0.8.ready"},
        {"Kitten Micro 40M", "KittenML/kitten-tts-micro-0.8", "kitten-tts-micro-0.8.ready"},
        {"Kitten Nano 15M", "KittenML/kitten-tts-nano-0.8-fp32", "kitten-tts-nano-0.8-fp32.ready"}};

    QString kittenModelId;
    QString kittenModelPath;
    QString kittenModelDisplay;
    for (const KittenModelChoice &model : models) {
      const QString marker = QDir(findKittenModelCacheDirectory()).filePath(
          QString::fromLatin1(model.marker));
      if (!QFileInfo::exists(marker)) continue;
      kittenModelId = QString::fromLatin1(model.id);
      kittenModelPath = marker;
      kittenModelDisplay = QString::fromLatin1(model.display);
      break;
    }

    if (!kittenModelId.isEmpty()) {
      struct KittenVoiceChoice {
        const char *id;
        const char *display;
      };
      const KittenVoiceChoice voices[] = {
          {"Bella", "🌸 Bella 🍒"},
          {"Rosie", "🌸 Rosie 🍉"},
          {"Kiki", "🌸 Kiki 🍭"},
          {"Luna", "🌸 Luna"},
          {"Jasper", "⚽ Jasper"},
          {"Bruno", "⚽ Bruno"},
          {"Hugo", "⚽ Hugo"},
          {"Leo", "⚽ Leo"}};
      for (const KittenVoiceChoice &voice : voices) {
        addVoice(QString::fromUtf8(voice.display),
                 QString(),
                 QString::fromLatin1(voice.id),
                 QStringLiteral("kitten"),
                 kittenModelPath,
                 kittenModelId,
                 language,
                 kittenModelDisplay);
      }
    }
  }

  int index = -1;
  if (!previousKey.isEmpty()) index = speakVoiceCombo->findData(previousKey, kSpeakKeyRole);
  if (index < 0 && language == QStringLiteral("en-us")) {
    index = speakVoiceCombo->findData(QStringLiteral("kokoro|af_kore"), kSpeakKeyRole);
  }
  if (index < 0 && speakVoiceCombo->count() > 0) index = 0;
  if (index >= 0) speakVoiceCombo->setCurrentIndex(index);

  if (speakVoiceCombo->count() == 0 && speakStatusLabel != nullptr) {
    speakStatusLabel->setText("No installed voice is available for this pronunciation. Run 1_dependencies.bat.");
  }
}

void MainWindow::refreshSpeakMicrophones() {
  if (speakMicCombo == nullptr) return;
  const int previousId = speakMicCombo->currentData().toInt();
  const QSignalBlocker blocker(speakMicCombo);
  speakMicCombo->clear();
  const QVector<MicrophoneRecorder::Device> devices = MicrophoneRecorder::devices();
  for (const MicrophoneRecorder::Device &device : devices) {
    speakMicCombo->addItem(device.name, device.id);
  }
  int index = speakMicCombo->findData(previousId);
  if (index < 0 && speakMicCombo->count() > 0) index = 0;
  if (index >= 0) speakMicCombo->setCurrentIndex(index);
}

QString MainWindow::currentSpeakAccentCode() const {
  return speakAccentCombo != nullptr
      ? speakAccentCombo->currentData().toString()
      : QStringLiteral("en-us");
}

int MainWindow::currentSpeakThreadCount() const {
  return speakThreadsCombo != nullptr ? speakThreadsCombo->currentData().toInt() : 0;
}

int MainWindow::currentSpeakBackend() const {
  return speakBackendCombo != nullptr
      ? speakBackendCombo->currentData().toInt()
      : static_cast<int>(KOKORO_BACKEND_CPU);
}

QString MainWindow::convertMandarinToPinyin(const QString &text, QString &error) const {
  const QString python = findChinesePhonemizerPython();
  if (!QFileInfo::exists(python)) {
    error = "Chinese pronunciation runtime is missing. Run 1_dependencies.bat.";
    return {};
  }

  const QString code = QStringLiteral(
      "import sys\n"
      "from pypinyin import lazy_pinyin, Style\n"
      "text=sys.stdin.read()\n"
      "parts=lazy_pinyin(text, style=Style.TONE, errors=lambda chars:list(chars))\n"
      "sys.stdout.write(' '.join(parts))\n");

  QProcess process;
  process.setProgram(python);
  process.setArguments({QStringLiteral("-B"), QStringLiteral("-c"), code});
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert(QStringLiteral("PYTHONDONTWRITEBYTECODE"), QStringLiteral("1"));
  environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
  process.setProcessEnvironment(environment);
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();
  if (!process.waitForStarted(5000)) {
    error = QString("Could not start the Chinese Pinyin converter: %1").arg(process.errorString());
    return {};
  }
  process.write(text.toUtf8());
  process.closeWriteChannel();
  if (!process.waitForFinished(10000)) {
    process.kill();
    process.waitForFinished(1000);
    error = "Chinese Pinyin conversion timed out.";
    return {};
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    const QString stderrText = QString::fromUtf8(process.readAllStandardError()).trimmed();
    error = stderrText.isEmpty()
        ? QString("Chinese Pinyin conversion failed with code %1.").arg(process.exitCode())
        : QString("Chinese Pinyin conversion failed: %1").arg(stderrText);
    return {};
  }

  QString result = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
  result.replace(QRegularExpression(QStringLiteral(R"(\s+([，。！？、；：,.!?;:]))")),
                 QStringLiteral("\\1"));
  result.replace(QRegularExpression(QStringLiteral(R"(([（(“‘])\s+)")),
                 QStringLiteral("\\1"));
  return result;
}

QString MainWindow::convertJapaneseToRomaji(const QString &text, QString &error) const {
  const QString python = findJapanesePhonemizerPython();
  if (!QFileInfo::exists(python)) {
    error = "Japanese pronunciation runtime is missing. Run 1_dependencies.bat.";
    return {};
  }

  const QString code = QStringLiteral(
      "import sys\n"
      "import cutlet\n"
      "text=sys.stdin.read()\n"
      "converter=cutlet.Cutlet('hepburn')\n"
      "converter.use_foreign_spelling=False\n"
      "sys.stdout.write(converter.romaji(text))\n");

  QProcess process;
  process.setProgram(python);
  process.setArguments({QStringLiteral("-B"), QStringLiteral("-c"), code});
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert(QStringLiteral("PYTHONDONTWRITEBYTECODE"), QStringLiteral("1"));
  environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
  process.setProcessEnvironment(environment);
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();
  if (!process.waitForStarted(5000)) {
    error = QString("Could not start the Japanese Romaji converter: %1").arg(process.errorString());
    return {};
  }
  process.write(text.toUtf8());
  process.closeWriteChannel();
  if (!process.waitForFinished(10000)) {
    process.kill();
    process.waitForFinished(1000);
    error = "Japanese Romaji conversion timed out.";
    return {};
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    const QString stderrText = QString::fromUtf8(process.readAllStandardError()).trimmed();
    error = stderrText.isEmpty()
        ? QString("Japanese Romaji conversion failed with code %1.").arg(process.exitCode())
        : QString("Japanese Romaji conversion failed: %1").arg(stderrText);
    return {};
  }

  const QString result = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
  if (result.isEmpty()) error = "No Japanese Romaji pronunciation was produced.";
  return result;
}

void MainWindow::updateSpeakGuide() {
  if (speakGuideBox == nullptr || speakGuideEdit == nullptr || speakTextEdit == nullptr) return;
  const QString text = currentSpeakTrainingText(speakTextEdit);
  const QString accent = currentSpeakAccentCode();
  const bool chinese = accent == QStringLiteral("zh");
  const bool japanese = accent == QStringLiteral("ja");
  const bool spanish = accent == QStringLiteral("es");
  const bool vietnamese = accent == QStringLiteral("vi_VN");

  QString guideName = QStringLiteral("IPA");
  if (chinese) guideName = QStringLiteral("Pinyin");
  else if (japanese) guideName = QStringLiteral("Romaji");
  else if (vietnamese) guideName = QStringLiteral("Vietnamese Syllables");
  speakGuideBox->setTitle(guideName);
  speakGuideEdit->setPlaceholderText(
      QStringLiteral("%1 updates automatically while you type.").arg(guideName));

  if (text.isEmpty()) {
    speakGuideEdit->clear();
    return;
  }

  QString output;
  QString error;
  bool ok = false;
  if (chinese) {
    output = convertMandarinToPinyin(text, error);
    ok = error.isEmpty() && !output.isEmpty();
  } else if (japanese) {
    output = convertJapaneseToRomaji(text, error);
    ok = error.isEmpty() && !output.isEmpty();
  } else if (vietnamese) {
    // Vietnamese already uses a Latin alphabet and its written diacritics
    // carry the vowel and tone information. Keep that readable spelling and
    // simply separate the written syllables for pronunciation practice.
    static const QRegularExpression vietnameseWordRe(
        QStringLiteral(R"([\p{L}\p{M}]+(?:['’][\p{L}\p{M}]+)?)"));
    QStringList syllables;
    auto matches = vietnameseWordRe.globalMatch(text);
    while (matches.hasNext()) syllables.append(matches.next().captured(0));
    output = syllables.join(QStringLiteral(" · "));
    ok = !output.isEmpty();
    if (!ok) error = QStringLiteral("No Vietnamese syllables were found.");
  } else if (spanish && ipaConverter != nullptr) {
    ok = ipaConverter->convertWithEspeak(text, QStringLiteral("es"), output, error);
  } else if (ipaConverter != nullptr) {
    const IpaConverter::Accent ipaAccent = accent == QStringLiteral("en-gb")
        ? IpaConverter::Accent::BritishRp
        : IpaConverter::Accent::GeneralAmerican;
    ok = ipaConverter->convertEnglish(text, ipaAccent, output, error);
  }

  if (!ok) {
    speakGuideEdit->clear();
    if (speakStatusLabel != nullptr && !error.isEmpty()) speakStatusLabel->setText(error);
    return;
  }

  speakGuideEdit->setPlainText(output);
  const bool recording = microphoneRecorder != nullptr && microphoneRecorder->isRecording();
  if (speakStatusLabel != nullptr && !recording && !speakWatcher.isRunning()) {
    speakStatusLabel->setText(QStringLiteral("%1 updated automatically.").arg(guideName));
  }
}

void MainWindow::generateSpeakAi() {
  if (speakWatcher.isRunning() || speakTextEdit == nullptr || speakVoiceCombo == nullptr) return;
  const QString text = currentSpeakTrainingText(speakTextEdit);
  if (text.isEmpty()) {
    speakStatusLabel->setText("Enter Training Text first.");
    return;
  }
  if (speakVoiceCombo->count() == 0 || speakVoiceCombo->currentIndex() < 0) {
    speakStatusLabel->setText("No installed voice is available for the selected pronunciation.");
    return;
  }

  if (microphoneRecorder != nullptr && microphoneRecorder->isRecording()) {
    stopSpeakRecording();
  }
  stopSpeakPlayback(true);

  const QString engine = speakVoiceCombo->currentData(kSpeakEngineRole).toString();
  const QString language = speakVoiceCombo->currentData(kSpeakLanguageRole).toString();
  const QString voiceId = speakVoiceCombo->currentData(kSpeakVoiceIdRole).toString();
  const QString voicePath = speakVoiceCombo->currentData(kSpeakVoicePathRole).toString();
  const QString modelPath = speakVoiceCombo->currentData(kSpeakModelPathRole).toString();
  const QString modelId = speakVoiceCombo->currentData(kSpeakModelIdRole).toString();

  SynthesisRequest request;
  request.engine = engine;
  request.text = text;
  request.speed = speakSpeedSpinBox != nullptr ? speakSpeedSpinBox->value() : 1.0;
  request.threads = currentSpeakThreadCount();
  request.backend = engine == QStringLiteral("kokoro")
      ? currentSpeakBackend()
      : static_cast<int>(KOKORO_BACKEND_CPU);
  request.cancelFlag = std::make_shared<std::atomic_bool>(false);
  speakCancelFlag = request.cancelFlag;

  request.modelPath = modelPath;
  request.voicePath = voicePath;
  request.useChineseFrontend = engine == QStringLiteral("kokoro") && language == QStringLiteral("zh");
  request.useJapaneseFrontend = engine == QStringLiteral("kokoro") && language == QStringLiteral("ja");
  request.espeakLanguage = (request.useChineseFrontend || request.useJapaneseFrontend)
      ? QStringLiteral("en-us")
      : language;
  request.phonemizerPythonPath = request.useJapaneseFrontend
      ? findJapanesePhonemizerPython()
      : findChinesePhonemizerPython();
  request.chinesePhonemizerScriptPath = findChinesePhonemizerScript();
  request.japanesePhonemizerScriptPath = findJapanesePhonemizerScript();
  request.kittenPythonPath = findKittenPython();
  request.kittenWorkerScriptPath = findKittenWorkerScript();
  request.kittenModelCacheDir = findKittenModelCacheDirectory();
  request.kittenModelId = modelId;
  request.kittenVoice = engine == QStringLiteral("kitten") ? voiceId : QString();
  request.piperPythonPath = findPiperPython();
  request.piperWorkerScriptPath = findPiperWorkerScript();

  if (engine == QStringLiteral("kokoro")) {
    if (!QFileInfo::exists(modelPath) || !QFileInfo::exists(voicePath)) {
      speakStatusLabel->setText("Selected Speak Kokoro model or voice is missing. Run 1_dependencies.bat.");
      speakCancelFlag.reset();
      return;
    }
    if (request.useChineseFrontend &&
        (!QFileInfo::exists(findChinesePhonemizerPython()) ||
         !QFileInfo::exists(findChinesePhonemizerScript()))) {
      speakStatusLabel->setText("Chinese pronunciation runtime is missing. Run 1_dependencies.bat.");
      speakCancelFlag.reset();
      return;
    }
    if (request.useJapaneseFrontend &&
        (!QFileInfo::exists(findJapanesePhonemizerPython()) ||
         !QFileInfo::exists(findJapanesePhonemizerScript()))) {
      speakStatusLabel->setText("Japanese pronunciation runtime is missing. Run 1_dependencies.bat.");
      speakCancelFlag.reset();
      return;
    }
  } else if (engine == QStringLiteral("kitten")) {
    if (!QFileInfo::exists(findKittenPython()) ||
        !QFileInfo::exists(findKittenWorkerScript()) ||
        !QDir(findKittenModelCacheDirectory()).exists() || modelId.isEmpty()) {
      speakStatusLabel->setText("KittenTTS Speak resources are missing. Run 1_dependencies.bat.");
      speakCancelFlag.reset();
      return;
    }
  } else if (engine == QStringLiteral("piper")) {
    if (!QFileInfo::exists(findPiperPython()) ||
        !QFileInfo::exists(findPiperWorkerScript()) ||
        voicePath.isEmpty() || !QFileInfo::exists(voicePath) ||
        !QFileInfo::exists(voicePath + QStringLiteral(".json"))) {
      speakStatusLabel->setText("Piper Speak resources are missing. Run 1_dependencies.bat.");
      speakCancelFlag.reset();
      return;
    }
  } else {
    speakStatusLabel->setText("Unsupported Speak voice engine.");
    speakCancelFlag.reset();
    return;
  }

  RuntimeLog::write(QString("Speak AI conversion requested: accent=%1 voice=%2 engine=%3 threads=%4 backend=%5 speed=%6")
                        .arg(language)
                        .arg(voiceId)
                        .arg(engine)
                        .arg(request.threads)
                        .arg(request.backend)
                        .arg(request.speed, 0, 'f', 2));
  speakProgress->setRange(0, 100);
  speakProgress->setValue(0);
  speakStatusLabel->setText("Preparing AI pronunciation...");
  speakWatcher.setFuture(QtConcurrent::run(synthesize, request));
  updateSpeakControls();
}

void MainWindow::speakAiFinished() {
  const SynthesisResult result = speakWatcher.result();
  speakCancelFlag.reset();
  if (result.canceled) {
    speakStatusLabel->setText("AI pronunciation conversion canceled.");
    speakProgress->setValue(0);
    updateSpeakControls();
    return;
  }
  if (!result.ok || result.pcm16.isEmpty() || result.sampleRate <= 0) {
    speakStatusLabel->setText(result.message.isEmpty()
                                  ? QStringLiteral("AI pronunciation conversion failed.")
                                  : result.message);
    speakProgress->setValue(0);
    updateSpeakControls();
    return;
  }

  speakAiPcm16 = trimSpeechSilence(result.pcm16, result.sampleRate);
  speakAiSampleRate = result.sampleRate;
  speakAiWaveform->setAudio(normalizedWaveformPcm(speakAiPcm16), speakAiSampleRate);
  speakProgress->setValue(100);
  speakStatusLabel->setText(QString("AI pronunciation ready: %1").arg(result.backendName));
  updateSpeakControls();
}

void MainWindow::startSpeakRecording() {
  if (microphoneRecorder == nullptr || microphoneRecorder->isRecording()) return;
  if (speakWatcher.isRunning()) {
    speakStatusLabel->setText("Wait for AI pronunciation conversion to finish first.");
    return;
  }
  stopSpeakPlayback(true);
  stopPlayback(true);
  speakUserPcm16.clear();
  speakUserSampleRate = 0;
  speakUserWaveform->clearAudio();

  const int deviceId = speakMicCombo != nullptr ? speakMicCombo->currentData().toInt() : -1;
  QString error;
  if (!microphoneRecorder->start(deviceId, error)) {
    speakStatusLabel->setText(error);
    updateSpeakControls();
    return;
  }

  speakUserSampleRate = microphoneRecorder->sampleRate();
  speakRecordUiTimer->start();
  speakStatusLabel->setText(QString("Recording microphone at %1 Hz...").arg(speakUserSampleRate));
  updateSpeakControls();
}

void MainWindow::updateSpeakRecordingWaveform() {
  if (microphoneRecorder == nullptr || !microphoneRecorder->isRecording()) return;
  const QByteArray preview = microphoneRecorder->snapshot();
  if (!preview.isEmpty()) {
    speakUserWaveform->setAudio(normalizedWaveformPcm(preview), microphoneRecorder->sampleRate());
  }
}

void MainWindow::stopSpeakRecording() {
  if (microphoneRecorder == nullptr || !microphoneRecorder->isRecording()) return;
  speakRecordUiTimer->stop();
  const int rate = microphoneRecorder->sampleRate();
  microphoneRecorder->stop();
  QByteArray recorded = microphoneRecorder->snapshot();
  recorded = trimSpeechSilence(recorded, rate);
  speakUserPcm16 = recorded;
  speakUserSampleRate = recorded.isEmpty() ? 0 : rate;
  if (recorded.isEmpty()) {
    speakUserWaveform->clearAudio();
    speakStatusLabel->setText("No microphone audio was recorded.");
  } else {
    speakUserWaveform->setAudio(normalizedWaveformPcm(recorded), rate);
    const double seconds = (recorded.size() / static_cast<double>(sizeof(qint16))) / rate;
    speakStatusLabel->setText(QString("Your pronunciation recorded: %1 s").arg(seconds, 0, 'f', 2));
  }
  updateSpeakControls();
}

void MainWindow::playSpeakAi() {
  if (speakAiPcm16.isEmpty() || speakAiSampleRate <= 0) return;
  playSpeakAudio(speakAiPcm16, speakAiSampleRate, speakAiWaveform);
}

void MainWindow::playSpeakUser() {
  if (speakUserPcm16.isEmpty() || speakUserSampleRate <= 0) return;
  playSpeakAudio(speakUserPcm16, speakUserSampleRate, speakUserWaveform);
}

void MainWindow::stopSpeakAi() {
  if (speakWatcher.isRunning() && speakCancelFlag) {
    speakCancelFlag->store(true, std::memory_order_relaxed);
    speakStatusLabel->setText("Canceling AI pronunciation conversion...");
    return;
  }
  if (speakPlaybackWaveform == speakAiWaveform) {
    stopSpeakPlayback(true);
    speakStatusLabel->setText("AI pronunciation playback stopped.");
  }
  updateSpeakControls();
}

void MainWindow::stopSpeakUser() {
  if (microphoneRecorder != nullptr && microphoneRecorder->isRecording()) {
    stopSpeakRecording();
    return;
  }
  if (speakPlaybackWaveform == speakUserWaveform) {
    stopSpeakPlayback(true);
    speakStatusLabel->setText("Your pronunciation playback stopped.");
  }
  updateSpeakControls();
}

void MainWindow::saveSpeakAi() {
  saveSpeakAudio(speakAiPcm16, speakAiSampleRate, QStringLiteral("AI_Pronunciation"));
}

void MainWindow::saveSpeakUser() {
  saveSpeakAudio(speakUserPcm16, speakUserSampleRate, QStringLiteral("Your_Pronunciation"));
}

void MainWindow::saveSpeakAudio(const QByteArray &pcm16,
                                int sampleRate,
                                const QString &suggestedBaseName) {
  if (pcm16.isEmpty() || sampleRate <= 0) return;
  QString codec = currentSingleAudioCodec();
  if (codec != QStringLiteral("m4a") && codec != QStringLiteral("wav")) {
    codec = QStringLiteral("mp3");
  }
  QString directory = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
  if (directory.isEmpty()) directory = QDir::homePath();
  const QString suggested = QDir(directory).filePath(suggestedBaseName + QStringLiteral(".") + codec);
  QString selectedFilter;
  if (codec == QStringLiteral("wav")) {
    selectedFilter = QStringLiteral("WAV audio (*.wav)");
  } else if (codec == QStringLiteral("m4a")) {
    selectedFilter = QStringLiteral("M4A audio (*.m4a)");
  } else {
    selectedFilter = QStringLiteral("MP3 audio (*.mp3)");
  }
  QString path = QFileDialog::getSaveFileName(
      this,
      "Save pronunciation audio",
      suggested,
      QStringLiteral("WAV audio (*.wav);;MP3 audio (*.mp3);;M4A audio (*.m4a)"),
      &selectedFilter);
  if (path.isEmpty()) return;
  if (QFileInfo(path).suffix().isEmpty()) {
    if (selectedFilter.startsWith(QStringLiteral("WAV"))) path += QStringLiteral(".wav");
    else if (selectedFilter.startsWith(QStringLiteral("M4A"))) path += QStringLiteral(".m4a");
    else path += QStringLiteral(".mp3");
  }

  QString error;
  if (!AudioExporter::saveMonoPcm16(path, pcm16, sampleRate, currentSingleAudioBitrate(), error)) {
    speakStatusLabel->setText(error);
    QMessageBox::warning(this, "FlyingWaves TTS Pro", error);
    return;
  }
  speakStatusLabel->setText(QString("Saved: %1").arg(QDir::toNativeSeparators(path)));
}

void MainWindow::playSpeakAudio(const QByteArray &pcm16,
                                int sampleRate,
                                WaveformWidget *waveform,
                                double startRatio) {
  if (pcm16.isEmpty() || sampleRate <= 0 || waveform == nullptr) return;
  if (microphoneRecorder != nullptr && microphoneRecorder->isRecording()) {
    stopSpeakRecording();
  }
  stopSpeakPlayback(false);
  stopPlayback(true);

  speakPlaybackPcm16 = pcm16;
  speakPlaybackSampleRate = sampleRate;
  speakPlaybackTotalSamples = speakPlaybackPcm16.size() / static_cast<qint64>(sizeof(qint16));
  startRatio = std::clamp(startRatio, 0.0, 1.0);
  speakPlaybackStartSample = static_cast<qint64>(
      std::llround(speakPlaybackTotalSamples * startRatio));
  if (speakPlaybackStartSample >= speakPlaybackTotalSamples) speakPlaybackStartSample = 0;
  speakPlaybackWaveform = waveform;

  WAVEFORMATEX format{};
  format.wFormatTag = WAVE_FORMAT_PCM;
  format.nChannels = 1;
  format.nSamplesPerSec = static_cast<DWORD>(sampleRate);
  format.wBitsPerSample = 16;
  format.nBlockAlign = static_cast<WORD>(format.nChannels * format.wBitsPerSample / 8);
  format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;

  MMRESULT code = waveOutOpen(&speakWaveOutHandle, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL);
  if (code != MMSYSERR_NOERROR) {
    speakWaveOutHandle = nullptr;
    speakPlaybackWaveform = nullptr;
    speakStatusLabel->setText(waveOutErrorText(code));
    updateSpeakControls();
    return;
  }

  speakWaveHeader = {};
  const qint64 byteOffset = speakPlaybackStartSample * static_cast<qint64>(sizeof(qint16));
  const qint64 remaining = speakPlaybackPcm16.size() - byteOffset;
  speakWaveHeader.lpData = speakPlaybackPcm16.data() + byteOffset;
  speakWaveHeader.dwBufferLength = static_cast<DWORD>(
      std::min<qint64>(remaining, std::numeric_limits<DWORD>::max()));

  code = waveOutPrepareHeader(speakWaveOutHandle, &speakWaveHeader, sizeof(speakWaveHeader));
  if (code != MMSYSERR_NOERROR) {
    const QString error = waveOutErrorText(code);
    waveOutClose(speakWaveOutHandle);
    speakWaveOutHandle = nullptr;
    speakPlaybackWaveform = nullptr;
    speakStatusLabel->setText(error);
    updateSpeakControls();
    return;
  }
  speakWaveHeaderPrepared = true;

  code = waveOutWrite(speakWaveOutHandle, &speakWaveHeader, sizeof(speakWaveHeader));
  if (code != MMSYSERR_NOERROR) {
    const QString error = waveOutErrorText(code);
    stopSpeakPlayback(false);
    speakStatusLabel->setText(error);
    updateSpeakControls();
    return;
  }

  waveform->setPositionRatio(speakPlaybackStartSample /
                             static_cast<double>(std::max<qint64>(1, speakPlaybackTotalSamples)));
  speakPlaybackTimer->start();
  speakStatusLabel->setText(waveform == speakAiWaveform
                                ? QStringLiteral("Playing AI pronunciation...")
                                : QStringLiteral("Playing your pronunciation..."));
  updateSpeakControls();
}

void MainWindow::stopSpeakPlayback(bool resetPosition) {
  if (speakPlaybackTimer != nullptr) speakPlaybackTimer->stop();
  WaveformWidget *waveform = speakPlaybackWaveform;

  if (speakWaveOutHandle != nullptr) {
    waveOutReset(speakWaveOutHandle);
    if (speakWaveHeaderPrepared) {
      waveOutUnprepareHeader(speakWaveOutHandle, &speakWaveHeader, sizeof(speakWaveHeader));
      speakWaveHeaderPrepared = false;
    }
    waveOutClose(speakWaveOutHandle);
    speakWaveOutHandle = nullptr;
  }

  speakWaveHeader = {};
  speakPlaybackPcm16.clear();
  speakPlaybackWaveform = nullptr;
  speakPlaybackStartSample = 0;
  speakPlaybackTotalSamples = 0;
  speakPlaybackSampleRate = 0;
  if (resetPosition && waveform != nullptr) waveform->setPositionRatio(0.0);
}

void MainWindow::updateSpeakPlaybackPosition() {
  if (speakWaveOutHandle == nullptr || speakPlaybackWaveform == nullptr ||
      speakPlaybackTotalSamples <= 0) return;

  qint64 currentSample = speakPlaybackStartSample;
  MMTIME time{};
  time.wType = TIME_SAMPLES;
  if (waveOutGetPosition(speakWaveOutHandle, &time, sizeof(time)) == MMSYSERR_NOERROR &&
      time.wType == TIME_SAMPLES) {
    currentSample = std::min<qint64>(
        speakPlaybackTotalSamples,
        speakPlaybackStartSample + static_cast<qint64>(time.u.sample));
  }
  speakPlaybackWaveform->setPositionRatio(
      currentSample / static_cast<double>(speakPlaybackTotalSamples));

  if ((speakWaveHeader.dwFlags & WHDR_DONE) != 0) {
    WaveformWidget *finishedWaveform = speakPlaybackWaveform;
    const bool ai = finishedWaveform == speakAiWaveform;
    stopSpeakPlayback(false);
    if (finishedWaveform != nullptr) finishedWaveform->setPositionRatio(1.0);
    speakStatusLabel->setText(ai
                                  ? QStringLiteral("AI pronunciation playback finished.")
                                  : QStringLiteral("Your pronunciation playback finished."));
    updateSpeakControls();
  }
}

void MainWindow::updateSpeakControls() {
  if (speakAiConvertButton == nullptr || speakRecordButton == nullptr) return;
  const bool generating = speakWatcher.isRunning();
  const bool recording = microphoneRecorder != nullptr && microphoneRecorder->isRecording();
  const bool playing = speakWaveOutHandle != nullptr;
  const bool hasText = speakTextEdit != nullptr && !currentSpeakTrainingText(speakTextEdit).isEmpty();
  const bool hasVoice = speakVoiceCombo != nullptr && speakVoiceCombo->count() > 0 &&
                        speakVoiceCombo->currentIndex() >= 0;
  const bool cpuOnlyVoice = hasVoice &&
      speakVoiceCombo->currentData(kSpeakEngineRole).toString() != QStringLiteral("kokoro");
  if (cpuOnlyVoice && speakBackendCombo != nullptr &&
      speakBackendCombo->currentData().toInt() != static_cast<int>(KOKORO_BACKEND_CPU)) {
    const QSignalBlocker blocker(speakBackendCombo);
    const int cpu = speakBackendCombo->findData(static_cast<int>(KOKORO_BACKEND_CPU));
    if (cpu >= 0) speakBackendCombo->setCurrentIndex(cpu);
  }

  speakAccentCombo->setEnabled(!generating && !recording);
  speakVoiceCombo->setEnabled(!generating && !recording);
  speakSpeedSlider->setEnabled(!generating && !recording);
  speakSpeedSpinBox->setEnabled(!generating && !recording);
  speakSpeedDefaultButton->setEnabled(!generating && !recording);
  speakTextEdit->setEnabled(!generating && !recording);
  speakMicCombo->setEnabled(!recording && !generating);
  if (auto *lessonCombo = findChild<QComboBox *>(QStringLiteral("speakBasicLessonCombo"))) {
    lessonCombo->setEnabled(!generating && !recording);
  }
  speakBackendCombo->setEnabled(!generating && !recording && !cpuOnlyVoice);
  speakThreadsCombo->setEnabled(!generating && !recording);

  speakAiConvertButton->setEnabled(hasText && hasVoice && !generating && !recording);
  speakAiPlayButton->setEnabled(!speakAiPcm16.isEmpty() && !generating && !recording);
  speakAiStopButton->setEnabled(generating || (playing && speakPlaybackWaveform == speakAiWaveform));
  speakAiSaveButton->setEnabled(!speakAiPcm16.isEmpty() && !generating && !recording);

  speakRecordButton->setEnabled(!recording && !generating && !playing);
  speakUserPlayButton->setEnabled(!speakUserPcm16.isEmpty() && !recording && !generating);
  speakUserStopButton->setEnabled(recording || (playing && speakPlaybackWaveform == speakUserWaveform));
  speakUserSaveButton->setEnabled(!speakUserPcm16.isEmpty() && !recording && !generating);
}


void MainWindow::updateEngineUi() {
  const bool zip = isZipVoiceSelected();
  const bool kitten = isKittenSelected();
  const bool piper = isPiperSelected();
  const bool cpuOnly = zip || kitten || piper;
  if (zipVoiceReferenceBox != nullptr) zipVoiceReferenceBox->setVisible(zip);

  refreshLanguageChoices();

  if (zip) {
    const QString code = currentLanguageCode();
    if (code != "en-us" && code != "en-gb" && code != "zh") {
      const int en = languageCombo->findData("en-us");
      if (en >= 0) languageCombo->setCurrentIndex(en);
    }
  } else if (kitten && currentLanguageCode() != "en-us") {
    const int en = languageCombo->findData("en-us");
    if (en >= 0) languageCombo->setCurrentIndex(en);
  }

  if (cpuOnly) {
    const int cpu = backendCombo->findData(static_cast<int>(KOKORO_BACKEND_CPU));
    if (cpu >= 0) backendCombo->setCurrentIndex(cpu);
  }
  refreshVoices();
  updateControls();
}

bool MainWindow::validateReady(QString &error) const {
  if (textEdit->toPlainText().trimmed().isEmpty()) {
    error = "Enter text to convert first.";
    return false;
  }
  if (modelCombo->count() == 0 || !QFileInfo::exists(currentModelPath())) {
    error = "Selected TTS model is not available. Run 1_dependencies.bat.";
    return false;
  }
  if (isZipVoiceSelected()) {
    const QString language = currentLanguageCode();
    if (language != "en-us" && language != "en-gb" && language != "zh") {
      error = "ZipVoice supports English and Chinese.";
      return false;
    }
    const QString zipDir = findZipVoiceModelDirectory();
    if (!QFileInfo::exists(findZipVoiceRuntime()) ||
        !QFileInfo::exists(QDir(zipDir).filePath("encoder.int8.onnx")) ||
        !QFileInfo::exists(QDir(zipDir).filePath("decoder.int8.onnx")) ||
        !QFileInfo::exists(QDir(zipDir).filePath("tokens.txt")) ||
        !QFileInfo::exists(QDir(zipDir).filePath("lexicon.txt")) ||
        !QDir(QDir(zipDir).filePath("espeak-ng-data")).exists() ||
        !QFileInfo::exists(findZipVoiceVocoder())) {
      error = "ZipVoice runtime or model resources are missing. Run 1_dependencies.bat.";
      return false;
    }
    if (currentVoicePath().isEmpty() || !QFileInfo::exists(currentVoicePath())) {
      error = "Load a ZipVoice reference WAV first.";
      return false;
    }
    if (currentZipVoiceReferenceText().isEmpty()) {
      error = "Enter the exact transcript of the ZipVoice reference WAV.";
      return false;
    }
  } else if (isKittenSelected()) {
    if (currentLanguageCode() != "en-us") {
      error = "KittenTTS 0.8.1 currently supports English (US) in FlyingWaves.";
      return false;
    }
    if (!QFileInfo::exists(findKittenPython()) ||
        !QFileInfo::exists(findKittenWorkerScript()) ||
        !QDir(findKittenModelCacheDirectory()).exists()) {
      error = "KittenTTS runtime or model resources are missing. Run 1_dependencies.bat.";
      return false;
    }
    if (currentKittenModelId().isEmpty()) {
      error = "KittenTTS model information is missing. Run 1_dependencies.bat.";
      return false;
    }
    if (voiceCombo->count() == 0 || currentVoiceId().isEmpty()) {
      error = "No KittenTTS voice is selected.";
      return false;
    }
  } else if (isPiperSelected()) {
    if (!QFileInfo::exists(findPiperPython()) ||
        !QFileInfo::exists(findPiperWorkerScript()) ||
        !QDir(findPiperVoicesDirectory()).exists()) {
      error = "Piper runtime or voice resources are missing. Run 1_dependencies.bat.";
      return false;
    }
    if (voiceCombo->count() == 0 || currentVoicePath().isEmpty() ||
        !QFileInfo::exists(currentVoicePath()) ||
        !QFileInfo::exists(currentVoicePath() + ".json")) {
      error = "No usable Piper voice was found for the selected language.";
      return false;
    }
  } else {
    if (voiceCombo->count() == 0 || !QFileInfo::exists(currentVoicePath())) {
      error = "No usable voice was found for the selected language.";
      return false;
    }
    if (currentLanguageCode() == "zh" &&
        (!QFileInfo::exists(findChinesePhonemizerPython()) ||
         !QFileInfo::exists(findChinesePhonemizerScript()))) {
      error = "Chinese phonemizer runtime is missing. Run 1_dependencies.bat.";
      return false;
    }
    if (currentLanguageCode() == "ja" &&
        (!QFileInfo::exists(findJapanesePhonemizerPython()) ||
         !QFileInfo::exists(findJapanesePhonemizerScript()))) {
      error = "Japanese phonemizer runtime is missing. Run 1_dependencies.bat.";
      return false;
    }
  }
  return true;
}

void MainWindow::invalidateBuffer() {
  if (busy) return;
  // Keep the last successful audio buffer playable and saveable even when
  // text, voice, model, speed, hardware, or thread settings change. The next
  // successful conversion replaces it; a failed conversion does not destroy it.
  if (!generatedPcm16.isEmpty()) {
    statusLabel->setText("Settings or text changed. Existing audio is retained until the next successful conversion.");
  }
  updateControls();
}

void MainWindow::convertOrCancel() {
  // Convert is exclusively the direct TTS-to-buffer action. It never starts,
  // stops, or otherwise controls the task queue.
  if (busy) {
    requestCancel();
    return;
  }
  if (queueRunActive || queueProcessing) return;
  generateAudio();
}

void MainWindow::handleQueueButton() {
  if (tabs == nullptr) return;
  const int tabIndex = tabs->currentIndex();
  if (tabIndex == 0) {
    if (editingQueueTaskId != 0) {
      updateQueueTaskFromTts();
    } else {
      queueCurrentTask();
    }
  } else if (tabIndex == 1) {
    if (queueRunActive || queueProcessing || queueWatcher.isRunning()) {
      stopQueuedTasks();
    } else {
      startQueuedTasks();
    }
  }
}

void MainWindow::queueCurrentTask() {
  QString error;
  if (!validateReady(error)) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro", error);
    return;
  }

  QueueTask task;
  task.id = nextQueueTaskId++;
  task.sequence = nextQueueSequence();
  task.text = textEdit->toPlainText().trimmed();
  task.engine = currentEngine();
  task.languageCode = currentLanguageCode();
  task.languageName = languageCombo->currentText();
  task.voiceId = currentVoiceId();
  task.voiceName = voiceCombo->currentText();
  task.voicePath = currentVoicePath();
  task.modelName = modelCombo->currentText();
  task.modelPath = currentModelPath();
  task.modelId = isKittenSelected() ? currentKittenModelId() : QString();
  task.zipVoiceReferenceAudioPath = isZipVoiceSelected() ? currentVoicePath() : QString();
  task.zipVoiceReferenceText = isZipVoiceSelected()
      ? currentZipVoiceReferenceText()
      : QString();
  task.backendName = (isZipVoiceSelected() || isKittenSelected() || isPiperSelected())
      ? QStringLiteral("CPU")
      : backendCombo->currentText();
  task.backend = (isZipVoiceSelected() || isKittenSelected() || isPiperSelected())
      ? static_cast<int>(KOKORO_BACKEND_CPU)
      : backendCombo->currentData().toInt();
  task.speed = speedSpinBox->value();
  task.state = QueueTaskState::Pending;
  task.statusText = "Queued";
  queueTasks.insert(task.id, task);

  addQueueTaskCard(task.id);

  static_cast<QueueListWidget *>(queueListWidget)->relayoutCards();
  resequencePendingQueueTasks();
  refreshQueueNumbers();
  refreshQueueItem(task.id);
  updateTaskTabTitle();
  updateQueueEmptyState();
  RuntimeLog::write(QString("Queued TTS task %1 | language=%2 voice=%3 model=%4 processor=%5 speed=%6")
                        .arg(task.sequence, 4, 10, QChar('0'))
                        .arg(task.languageCode)
                        .arg(task.voiceId)
                        .arg(task.modelName)
                        .arg(task.backendName)
                        .arg(task.speed, 0, 'f', 2));
  // Adding a queue task consumes the current editor text. Direct Convert does
  // not clear it; only Add Queue and Update Queue clear the TTS editor.
  textEdit->clear();
  saveSettings();
  updateControls();
}

void MainWindow::updateQueueTaskFromTts() {
  if (editingQueueTaskId == 0) return;

  auto it = queueTasks.find(editingQueueTaskId);
  if (it == queueTasks.end()) {
    editingQueueTaskId = 0;
    setQueueButtonMode(QueueButtonMode::Add);
    updateControls();
    return;
  }

  QString error;
  if (!validateReady(error)) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro", error);
    return;
  }

  QueueTask &task = it.value();
  task.text = textEdit->toPlainText().trimmed();
  task.engine = currentEngine();
  task.languageCode = currentLanguageCode();
  task.languageName = languageCombo->currentText();
  task.voiceId = currentVoiceId();
  task.voiceName = voiceCombo->currentText();
  task.voicePath = currentVoicePath();
  task.modelName = modelCombo->currentText();
  task.modelPath = currentModelPath();
  task.modelId = isKittenSelected() ? currentKittenModelId() : QString();
  task.zipVoiceReferenceAudioPath = isZipVoiceSelected() ? currentVoicePath() : QString();
  task.zipVoiceReferenceText = isZipVoiceSelected()
      ? currentZipVoiceReferenceText()
      : QString();
  task.backendName = (isZipVoiceSelected() || isKittenSelected() || isPiperSelected())
      ? QStringLiteral("CPU")
      : backendCombo->currentText();
  task.backend = (isZipVoiceSelected() || isKittenSelected() || isPiperSelected())
      ? static_cast<int>(KOKORO_BACKEND_CPU)
      : backendCombo->currentData().toInt();
  task.speed = speedSpinBox->value();
  task.state = QueueTaskState::Pending;
  task.statusText.clear();

  const quint64 updatedTaskId = task.id;
  refreshQueueItem(updatedTaskId);
  resequencePendingQueueTasks();
  refreshQueueNumbers();
  RuntimeLog::write(QString("Updated queued TTS task %1 | language=%2 voice=%3 model=%4 processor=%5 speed=%6")
                        .arg(task.sequence, 4, 10, QChar('0'))
                        .arg(task.languageCode)
                        .arg(task.voiceId)
                        .arg(task.modelName)
                        .arg(task.backendName)
                        .arg(task.speed, 0, 'f', 2));

  editingQueueTaskId = 0;
  textEdit->clear();
  setQueueButtonMode(QueueButtonMode::Add);
  statusLabel->setText(QString("Updated queue task %1.").arg(task.sequence, 4, 10, QChar('0')));
  saveSettings();
  updateControls();
}

QListWidgetItem *MainWindow::queueItemForId(quint64 taskId) const {
  if (queueListWidget == nullptr) return nullptr;
  for (int i = 0; i < queueListWidget->count(); ++i) {
    QListWidgetItem *item = queueListWidget->item(i);
    if (item != nullptr &&
        item->data(Qt::UserRole).toULongLong() == taskId) {
      return item;
    }
  }
  return nullptr;
}

void MainWindow::addQueueTaskCard(quint64 taskId) {
  if (queueListWidget == nullptr) return;
  const auto taskIt = queueTasks.constFind(taskId);
  if (taskIt == queueTasks.constEnd()) return;

  auto *item = new QListWidgetItem();
  item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(taskId));
  item->setSizeHint(QSize(280, 102));
  queueListWidget->addItem(item);

  auto *block = new QueueTaskBlock(
      static_cast<QueueListWidget *>(queueListWidget),
      item,
      [this](quint64 id) { loadQueueTaskToTts(id); },
      queueListWidget);
  block->setObjectName("queueTaskBlock");
  block->setStyleSheet(
      "QFrame#queueTaskBlock { background: #FFFFFF; border: 1px solid #B9C6D2; "
      "border-radius: 7px; }"
      "QFrame#queueTaskBlock:hover { border-color: #88A9C7; background: #FCFDFE; }");
  auto *blockLayout = new QHBoxLayout(block);
  blockLayout->setContentsMargins(8, 8, 7, 8);
  blockLayout->setSpacing(7);

  auto *numberLabel = new QLabel(block);
  numberLabel->setObjectName("queueNumber");
  numberLabel->setFixedSize(28, 28);
  numberLabel->setAlignment(Qt::AlignCenter);
  numberLabel->setStyleSheet(
      "QLabel#queueNumber { background: #E9F3EC; border: 1px solid #9BC8A7; "
      "border-radius: 5px; color: #2F6F40; font-weight: 700; }");
  numberLabel->setAttribute(Qt::WA_TransparentForMouseEvents);

  auto *textColumn = new QVBoxLayout();
  textColumn->setContentsMargins(0, 0, 0, 0);
  textColumn->setSpacing(2);
  auto *fileLabel = new QLabel(block);
  fileLabel->setObjectName("queueFileName");
  fileLabel->setStyleSheet("font-weight: 700; color: #263746;");
  fileLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  fileLabel->setLayoutDirection(Qt::LeftToRight);
  fileLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  auto *modelLabel = new QLabel(block);
  modelLabel->setObjectName("queueModelHardware");
  modelLabel->setStyleSheet("color: #3E5568;");
  modelLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  modelLabel->setLayoutDirection(Qt::LeftToRight);
  modelLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  auto *detailsLabel = new QLabel(block);
  detailsLabel->setObjectName("queueDetails");
  detailsLabel->setStyleSheet("color: #526779;");
  detailsLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  detailsLabel->setLayoutDirection(Qt::LeftToRight);
  detailsLabel->setWordWrap(true);
  detailsLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
  textColumn->addWidget(fileLabel);
  textColumn->addWidget(modelLabel);
  textColumn->addWidget(detailsLabel);

  auto *deleteButton = new QToolButton(block);
  deleteButton->setText(QString::fromUtf8("×"));
  deleteButton->setToolTip("Remove task");
  deleteButton->setFocusPolicy(Qt::NoFocus);
  deleteButton->setCursor(Qt::PointingHandCursor);
  deleteButton->setFixedSize(28, 28);
  deleteButton->setStyleSheet(
      "QToolButton { border: none; border-radius: 5px; color: #A43C3C; "
      "font-size: 20px; font-weight: 700; background: transparent; }"
      "QToolButton:hover { background: #FCECEC; color: #C62828; }"
      "QToolButton:pressed { background: #F5D6D6; }");
  connect(deleteButton, &QToolButton::clicked, this, [this, item]() {
    if (item != nullptr) {
      removeQueueTask(item->data(Qt::UserRole).toULongLong());
    }
  });

  blockLayout->addWidget(numberLabel, 0, Qt::AlignTop);
  blockLayout->addLayout(textColumn, 1);
  blockLayout->addWidget(deleteButton, 0, Qt::AlignTop);
  queueListWidget->setItemWidget(item, block);
}

void MainWindow::refreshQueueItem(quint64 taskId) {
  const auto it = queueTasks.constFind(taskId);
  if (it == queueTasks.constEnd()) return;
  QListWidgetItem *item = queueItemForId(taskId);
  if (item == nullptr) return;
  QWidget *block = queueListWidget->itemWidget(item);
  if (block == nullptr) return;

  auto *fileLabel = block->findChild<QLabel *>("queueFileName");
  auto *modelLabel = block->findChild<QLabel *>("queueModelHardware");
  auto *detailsLabel = block->findChild<QLabel *>("queueDetails");
  if (fileLabel != nullptr) {
    fileLabel->setText(QString(QChar(0x200E)) +
                       queueFileName(it->sequence, it->text, currentQueueAudioCodec()));
  }
  if (modelLabel != nullptr) {
    modelLabel->setText(QString("%1 %2 %3")
                            .arg(it->modelName)
                            .arg(QString::fromUtf8("➜"))
                            .arg(it->backendName));
  }
  if (detailsLabel != nullptr) {
    detailsLabel->setText(QString(QChar(0x200E)) +
                          QString("%1 %2 @ %3x")
                              .arg(it->languageName)
                              .arg(it->voiceName)
                              .arg(it->speed, 0, 'f', 2));
  }
}

void MainWindow::refreshQueueNumbers() {
  if (queueListWidget == nullptr) return;
  for (int row = 0; row < queueListWidget->count(); ++row) {
    QListWidgetItem *item = queueListWidget->item(row);
    if (item == nullptr) continue;
    QWidget *block = queueListWidget->itemWidget(item);
    if (block == nullptr) continue;
    if (QLabel *numberLabel = block->findChild<QLabel *>("queueNumber")) {
      numberLabel->setText(QString::number(row + 1));
    }
  }
}

void MainWindow::updateTaskTabTitle() {
  if (tabs == nullptr) return;
  const int taskCount = queueListWidget != nullptr ? queueListWidget->count() : 0;
  tabs->setTabText(1, taskCount > 0
      ? QString("Task (%1)").arg(taskCount)
      : QStringLiteral("Task"));
}

void MainWindow::updateQueueEmptyState() {
  if (queueEmptyLabel == nullptr || queueListWidget == nullptr) return;
  queueEmptyLabel->setVisible(queueListWidget->count() == 0);
}

void MainWindow::removeQueueTask(quint64 taskId) {
  auto it = queueTasks.find(taskId);
  if (it == queueTasks.end()) return;

  if (queueProcessing && activeQueueTaskId == taskId) {
    it->state = QueueTaskState::Canceling;
    it->statusText = "Removing current task...";
    if (activeQueueCancelFlag) {
      activeQueueCancelFlag->store(true, std::memory_order_relaxed);
    }
    refreshQueueItem(taskId);
    updateTaskTabTitle();
    return;
  }

  QListWidgetItem *item = queueItemForId(taskId);
  if (item != nullptr) {
    QWidget *block = queueListWidget->itemWidget(item);
    queueListWidget->removeItemWidget(item);
    if (block != nullptr) block->deleteLater();
    const int row = queueListWidget->row(item);
    delete queueListWidget->takeItem(row);
  }
  queueTasks.remove(taskId);
  if (editingQueueTaskId == taskId) {
    editingQueueTaskId = 0;
    if (tabs != nullptr && tabs->currentIndex() == 0) {
      setQueueButtonMode(QueueButtonMode::Add);
    }
  }
  resequencePendingQueueTasks();
  refreshQueueNumbers();
  static_cast<QueueListWidget *>(queueListWidget)->relayoutCards();
  updateTaskTabTitle();
  updateQueueEmptyState();
  updateControls();
}

void MainWindow::resetTaskProgress() {
  if (queueRunUiTimer != nullptr) queueRunUiTimer->stop();
  queueRunElapsed.invalidate();
  if (taskProgress != nullptr) {
    taskProgress->setRange(0, 100);
    taskProgress->setValue(0);
    taskProgress->setFormat("%p%");
    taskProgress->setTextVisible(true);
  }
  if (taskElapsedLabel != nullptr) taskElapsedLabel->setText("Elapsed: 0:00");
  if (taskTotalLabel != nullptr) taskTotalLabel->setText("Total: --");
}

void MainWindow::updateTaskProgressTime(bool final) {
  if (!queueRunElapsed.isValid()) return;
  const double seconds = queueRunElapsed.elapsed() / 1000.0;
  const QString elapsed = formatTime(seconds);
  if (taskElapsedLabel != nullptr) {
    taskElapsedLabel->setText(QString("Elapsed: %1").arg(elapsed));
  }
  if (final && taskTotalLabel != nullptr) {
    taskTotalLabel->setText(QString("Total: %1").arg(elapsed));
  }
}

void MainWindow::clearQueuedTasks() {
  if (queueRunActive || queueProcessing || queueWatcher.isRunning() ||
      queueListWidget == nullptr) {
    updateControls();
    return;
  }

  queueListWidget->clear();
  queueTasks.clear();
  editingQueueTaskId = 0;
  nextQueueTaskId = 1;
  queueRunTotalTasks = 0;
  queueRunCompletedTasks = 0;
  resetTaskProgress();
  if (tabs != nullptr && tabs->currentIndex() == 0) {
    setQueueButtonMode(QueueButtonMode::Add);
  }
  updateTaskTabTitle();
  updateQueueEmptyState();
  updateControls();
  RuntimeLog::write("All queued TTS task cards cleared.");
}

void MainWindow::stopQueuedTasks() {
  const bool active = queueRunActive || queueProcessing || queueWatcher.isRunning();
  if (!active || queueStopRequested) {
    updateControls();
    return;
  }

  queueRunActive = false;
  queueStopRequested = true;
  if (queueProcessing && activeQueueTaskId != 0) {
    auto it = queueTasks.find(activeQueueTaskId);
    if (it != queueTasks.end()) {
      it->statusText = "Stopping";
      refreshQueueItem(activeQueueTaskId);
    }
    if (activeQueueCancelFlag) {
      activeQueueCancelFlag->store(true, std::memory_order_relaxed);
    }
    RuntimeLog::write("Queue stop requested; attempting to cancel the current task.");
  } else {
    queueStopRequested = false;
    if (queueRunUiTimer != nullptr) queueRunUiTimer->stop();
    updateTaskProgressTime(true);
    RuntimeLog::write("Queue stopped before another task was started.");
    if (tabs != nullptr && tabs->currentIndex() == 1) {
      setQueueButtonMode(QueueButtonMode::Start);
    }
  }
  updateControls();
}

bool MainWindow::hasPendingQueueTasks() const {
  if (queueListWidget == nullptr) return false;
  for (int row = 0; row < queueListWidget->count(); ++row) {
    QListWidgetItem *item = queueListWidget->item(row);
    if (item == nullptr) continue;
    const quint64 id = item->data(Qt::UserRole).toULongLong();
    const auto it = queueTasks.constFind(id);
    if (it != queueTasks.constEnd() &&
        (it->state == QueueTaskState::Pending || it->state == QueueTaskState::Failed)) {
      return true;
    }
  }
  return false;
}

void MainWindow::startQueuedTasks() {
  if (busy || queueProcessing || queueWatcher.isRunning() || !hasPendingQueueTasks()) {
    updateControls();
    return;
  }

  // A failed queue card remains in the Task tab so the user can correct the
  // underlying problem and press Start again.  Re-arm those failed cards only
  // when a new queue run is explicitly requested; a failure is never retried
  // automatically inside the same run.
  if (queueListWidget != nullptr) {
    for (int row = 0; row < queueListWidget->count(); ++row) {
      QListWidgetItem *item = queueListWidget->item(row);
      if (item == nullptr) continue;
      const quint64 id = item->data(Qt::UserRole).toULongLong();
      auto it = queueTasks.find(id);
      if (it != queueTasks.end() && it->state == QueueTaskState::Failed) {
        it->state = QueueTaskState::Pending;
        it->statusText = "Queued";
        refreshQueueItem(id);
      }
    }
  }

  resequencePendingQueueTasks();
  queueRunTotalTasks = 0;
  queueRunCompletedTasks = 0;
  if (queueListWidget != nullptr) {
    for (int row = 0; row < queueListWidget->count(); ++row) {
      QListWidgetItem *item = queueListWidget->item(row);
      if (item == nullptr) continue;
      const quint64 id = item->data(Qt::UserRole).toULongLong();
      const auto it = queueTasks.constFind(id);
      if (it != queueTasks.constEnd() && it->state == QueueTaskState::Pending) {
        ++queueRunTotalTasks;
      }
    }
  }
  if (taskProgress != nullptr) {
    taskProgress->setRange(0, 100);
    taskProgress->setValue(0);
    taskProgress->setFormat("%p%");
    taskProgress->setTextVisible(true);
  }
  if (taskElapsedLabel != nullptr) taskElapsedLabel->setText("Elapsed: 0:00");
  if (taskTotalLabel != nullptr) taskTotalLabel->setText("Total: --");
  queueRunElapsed.restart();
  if (queueRunUiTimer != nullptr) queueRunUiTimer->start();
  queueStopRequested = false;
  queueRunActive = true;
  if (tabs != nullptr && tabs->currentIndex() == 1) {
    setQueueButtonMode(QueueButtonMode::Stop);
  }
  RuntimeLog::write("Queue run requested from Queue button on Task tab.");
  startNextQueuedTask();
}

void MainWindow::startNextQueuedTask() {
  if (!queueRunActive || queueProcessing || busy || queueWatcher.isRunning() || queueListWidget == nullptr) {
    updateControls();
    return;
  }

  quint64 nextId = 0;
  for (int row = 0; row < queueListWidget->count(); ++row) {
    QListWidgetItem *item = queueListWidget->item(row);
    if (item == nullptr) continue;
    const quint64 id = item->data(Qt::UserRole).toULongLong();
    const auto it = queueTasks.constFind(id);
    if (it != queueTasks.constEnd() && it->state == QueueTaskState::Pending) {
      nextId = id;
      break;
    }
  }

  if (nextId == 0) {
    queueRunActive = false;
    if (queueRunTotalTasks > 0 && taskProgress != nullptr) {
      taskProgress->setRange(0, 100);
      taskProgress->setValue(100);
      taskProgress->setFormat("%p%");
      taskProgress->setTextVisible(true);
    }
    if (queueRunUiTimer != nullptr) queueRunUiTimer->stop();
    updateTaskProgressTime(true);
    RuntimeLog::write("Queue run complete: no pending tasks remain.");
    if (tabs != nullptr && tabs->currentIndex() == 1) {
      setQueueButtonMode(QueueButtonMode::Start);
    }
    updateTaskTabTitle();
    updateQueueEmptyState();
    updateControls();
    return;
  }

  auto it = queueTasks.find(nextId);
  if (it == queueTasks.end()) return;
  QueueTask &task = it.value();
  task.state = QueueTaskState::Running;
  task.statusText = "Starting";
  activeQueueTaskId = task.id;
  activeQueueCancelFlag = std::make_shared<std::atomic_bool>(false);
  queueProcessing = true;
  refreshQueueItem(task.id);
  updateTaskTabTitle();
  updateControls();

  SynthesisRequest request;
  request.engine = task.engine;
  request.modelPath = task.modelPath;
  request.voicePath = task.voicePath;
  request.text = task.text;
  request.zipVoiceRuntimePath = findZipVoiceRuntime();
  request.zipVoiceModelDir = findZipVoiceModelDirectory();
  request.zipVoiceVocoderPath = findZipVoiceVocoder();
  request.zipVoiceReferenceAudioPath = task.zipVoiceReferenceAudioPath;
  request.zipVoiceReferenceText = task.zipVoiceReferenceText;
  request.zipVoiceNumSteps = 4;
  request.kittenPythonPath = findKittenPython();
  request.kittenWorkerScriptPath = findKittenWorkerScript();
  request.kittenModelCacheDir = findKittenModelCacheDirectory();
  request.kittenModelId = task.modelId;
  request.kittenVoice = task.engine == "kitten" ? task.voiceId : QString();
  request.piperPythonPath = findPiperPython();
  request.piperWorkerScriptPath = findPiperWorkerScript();
  request.useChineseFrontend = task.engine == "kokoro" && task.languageCode == "zh";
  request.useJapaneseFrontend = task.engine == "kokoro" && task.languageCode == "ja";
  request.espeakLanguage = (request.useChineseFrontend || request.useJapaneseFrontend)
      ? QStringLiteral("en-us")
      : task.languageCode;
  request.phonemizerPythonPath = request.useJapaneseFrontend
      ? findJapanesePhonemizerPython()
      : findChinesePhonemizerPython();
  request.chinesePhonemizerScriptPath = findChinesePhonemizerScript();
  request.japanesePhonemizerScriptPath = findJapanesePhonemizerScript();
  request.speed = task.speed;
  request.threads = currentThreadCount();
  request.backend = task.backend;
  request.cancelFlag = activeQueueCancelFlag;

  RuntimeLog::write(QString("Queue processing started: %1 | language=%2 voice=%3 model=%4 processor=%5 speed=%6")
                        .arg(queueFileName(task.sequence, task.text, currentQueueAudioCodec()))
                        .arg(task.languageCode)
                        .arg(task.voiceId)
                        .arg(task.modelName)
                        .arg(task.backendName)
                        .arg(task.speed, 0, 'f', 2));
  queueWatcher.setFuture(QtConcurrent::run(synthesize, request));
}

void MainWindow::queueSynthesisFinished() {
  const quint64 taskId = activeQueueTaskId;
  const SynthesisResult result = queueWatcher.result();
  activeQueueTaskId = 0;
  queueProcessing = false;
  activeQueueCancelFlag.reset();

  auto it = queueTasks.find(taskId);
  if (it == queueTasks.end()) {
    updateControls();
    startNextQueuedTask();
    return;
  }

  QueueTask &task = it.value();
  if (queueStopRequested) {
    queueStopRequested = false;
    queueRunActive = false;
    if (queueRunUiTimer != nullptr) queueRunUiTimer->stop();
    updateTaskProgressTime(true);
    task.state = QueueTaskState::Pending;
    task.statusText = "Queued";
    RuntimeLog::write(QString("Queue stopped; current task retained: %1")
                          .arg(queueFileName(task.sequence, task.text, currentQueueAudioCodec())));
    refreshQueueItem(taskId);
    if (tabs != nullptr && tabs->currentIndex() == 1) {
      setQueueButtonMode(QueueButtonMode::Start);
    }
    refreshQueueNumbers();
    static_cast<QueueListWidget *>(queueListWidget)->relayoutCards();
    updateTaskTabTitle();
    updateQueueEmptyState();
    updateControls();
    return;
  }
  if (task.state == QueueTaskState::Canceling) {
    if (queueRunActive && queueRunTotalTasks > 0) {
      queueRunCompletedTasks = std::min(queueRunCompletedTasks + 1, queueRunTotalTasks);
    }
    RuntimeLog::write(QString("Queued TTS task removed: %1").arg(queueFileName(task.sequence, task.text, currentQueueAudioCodec())));
    QListWidgetItem *item = queueItemForId(taskId);
    if (item != nullptr) {
      QWidget *block = queueListWidget->itemWidget(item);
      queueListWidget->removeItemWidget(item);
      if (block != nullptr) block->deleteLater();
      const int row = queueListWidget->row(item);
      delete queueListWidget->takeItem(row);
    }
    queueTasks.remove(taskId);
  } else if (result.canceled) {
    task.state = QueueTaskState::Pending;
    task.statusText = "Queued";
    refreshQueueItem(taskId);
  } else if (!result.ok) {
    if (queueRunActive && queueRunTotalTasks > 0) {
      queueRunCompletedTasks = std::min(queueRunCompletedTasks + 1, queueRunTotalTasks);
    }
    task.state = QueueTaskState::Failed;
    task.statusText = QString("Failed: %1").arg(result.message);
    RuntimeLog::write(QString("Queued TTS task failed: %1 | %2")
                          .arg(queueFileName(task.sequence, task.text, currentQueueAudioCodec()))
                          .arg(result.message));
    refreshQueueItem(taskId);
  } else {
    if (queueRunActive && queueRunTotalTasks > 0) {
      queueRunCompletedTasks = std::min(queueRunCompletedTasks + 1, queueRunTotalTasks);
    }
    QString outputFolder = queueOutputFolderEdit != nullptr
        ? queueOutputFolderEdit->text().trimmed()
        : QString();
    if (outputFolder.isEmpty()) outputFolder = defaultQueueOutputFolder();
    outputFolder = QDir::cleanPath(outputFolder);
    QDir outputDir(outputFolder);
    QString saveError;
    if (!outputDir.exists() && !QDir().mkpath(outputFolder)) {
      saveError = QString("Could not create queue output folder: %1")
                      .arg(QDir::toNativeSeparators(outputFolder));
    }

    // Codec, bit-rate, and output folder are global Setting-tab choices, not
    // properties stored inside a project or queue task.
    const QString outputPath = outputDir.filePath(
        queueFileName(task.sequence, task.text, currentQueueAudioCodec()));
    if (saveError.isEmpty() &&
        !AudioExporter::saveMonoPcm16(
            outputPath,
            result.pcm16,
            result.sampleRate,
            currentQueueAudioBitrate(),
            saveError)) {
      // saveError is populated by AudioExporter.
    }

    if (!saveError.isEmpty()) {
      task.state = QueueTaskState::Failed;
      task.statusText = QString("Save failed: %1").arg(saveError);
      RuntimeLog::write(QString("Queued TTS save failed: %1 | %2")
                            .arg(outputPath)
                            .arg(saveError));
    } else {
      RuntimeLog::write(QString("Queued TTS saved: %1")
                            .arg(QDir::toNativeSeparators(outputPath)));
      QListWidgetItem *item = queueItemForId(taskId);
      if (item != nullptr) {
        QWidget *block = queueListWidget->itemWidget(item);
        queueListWidget->removeItemWidget(item);
        if (block != nullptr) block->deleteLater();
        const int row = queueListWidget->row(item);
        delete queueListWidget->takeItem(row);
      }
      queueTasks.remove(taskId);
      if (editingQueueTaskId == taskId) {
        editingQueueTaskId = 0;
        if (tabs != nullptr && tabs->currentIndex() == 0) setQueueButtonMode(QueueButtonMode::Add);
      }
    }
    if (queueTasks.contains(taskId)) refreshQueueItem(taskId);
  }

  if (queueRunActive && queueRunTotalTasks > 0 && taskProgress != nullptr) {
    taskProgress->setRange(0, 100);
    taskProgress->setValue(std::clamp(
        (queueRunCompletedTasks * 100) / queueRunTotalTasks, 0, 100));
    taskProgress->setFormat("%p%");
    taskProgress->setTextVisible(true);
  }

  refreshQueueNumbers();
  static_cast<QueueListWidget *>(queueListWidget)->relayoutCards();
  updateTaskTabTitle();
  updateQueueEmptyState();
  updateControls();
  if (queueRunActive) startNextQueuedTask();
}

void MainWindow::generateAudio() {
  QString error;
  if (!validateReady(error)) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro", error);
    return;
  }

  generationProgress->setRange(0, 100);
  generationProgress->setValue(0);
  generationProgress->setTextVisible(true);
  generationProgress->setFormat("%p%");
  workerProgressText = "Preparing";
  generationElapsed.restart();

  activeCancelFlag = std::make_shared<std::atomic_bool>(false);

  SynthesisRequest request;
  request.engine = currentEngine();
  request.modelPath = currentModelPath();
  request.voicePath = currentVoicePath();
  request.text = textEdit->toPlainText().trimmed();
  request.zipVoiceRuntimePath = findZipVoiceRuntime();
  request.zipVoiceModelDir = findZipVoiceModelDirectory();
  request.zipVoiceVocoderPath = findZipVoiceVocoder();
  request.zipVoiceReferenceAudioPath = isZipVoiceSelected() ? currentVoicePath() : QString();
  request.zipVoiceReferenceText = isZipVoiceSelected()
      ? currentZipVoiceReferenceText()
      : QString();
  request.zipVoiceNumSteps = 4;
  request.kittenPythonPath = findKittenPython();
  request.kittenWorkerScriptPath = findKittenWorkerScript();
  request.kittenModelCacheDir = findKittenModelCacheDirectory();
  request.kittenModelId = currentKittenModelId();
  request.kittenVoice = isKittenSelected() ? currentVoiceId() : QString();
  request.piperPythonPath = findPiperPython();
  request.piperWorkerScriptPath = findPiperWorkerScript();
  request.useChineseFrontend = currentEngine() == "kokoro" && currentLanguageCode() == "zh";
  request.useJapaneseFrontend = currentEngine() == "kokoro" && currentLanguageCode() == "ja";
  request.espeakLanguage = (request.useChineseFrontend || request.useJapaneseFrontend)
      ? QStringLiteral("en-us")
      : currentLanguageCode();
  request.phonemizerPythonPath = request.useJapaneseFrontend
      ? findJapanesePhonemizerPython()
      : findChinesePhonemizerPython();
  request.chinesePhonemizerScriptPath = findChinesePhonemizerScript();
  request.japanesePhonemizerScriptPath = findJapanesePhonemizerScript();
  request.speed = speedSpinBox->value();
  request.threads = currentThreadCount();
  request.backend = backendCombo->currentData().toInt();
  request.cancelFlag = activeCancelFlag;

  RuntimeLog::write(QString("Convert requested: engine=%1 language=%2 voice=%3 model=%4 processor=%5 threads=%6 speed=%7")
                        .arg(currentEngine())
                        .arg(currentLanguageCode())
                        .arg(currentVoiceId())
                        .arg(modelCombo->currentText())
                        .arg(isZipVoiceSelected()
                                 ? QStringLiteral("CPU (sherpa-onnx)")
                                 : (isKittenSelected()
                                        ? QStringLiteral("CPU (KittenTTS)")
                                        : (isPiperSelected()
                                               ? QStringLiteral("CPU (Piper/ONNX Runtime)")
                                               : backendCombo->currentText())))
                        .arg(currentThreadCount())
                        .arg(speedSpinBox->value(), 0, 'f', 2));

  RuntimeLog::setStage("Starting TTS conversion");
  setBusy(true);
  statusLabel->setText("Preparing conversion...");
  generationUiTimer->start();
  watcher.setFuture(QtConcurrent::run(synthesize, request));
}

void MainWindow::requestCancel() {
  if (!busy || !activeCancelFlag) return;
  activeCancelFlag->store(true, std::memory_order_relaxed);
  workerProgressText = "Cancel requested";
  statusLabel->setText("Cancel requested. Stopping isolated TTS worker...");
  updateConvertButtonAppearance();
}

void MainWindow::updateGenerationUi() {
  if (!busy) return;

  const double elapsedSeconds = generationElapsed.isValid()
      ? generationElapsed.elapsed() / 1000.0
      : 0.0;
  const QString stage = workerProgressText.isEmpty() ? "Converting" : workerProgressText;

  if (generationProgress->minimum() != 0 || generationProgress->maximum() != 100) {
    generationProgress->setRange(0, 100);
  }
  generationProgress->setFormat("%p%");
  if (!activeCancelFlag || !activeCancelFlag->load(std::memory_order_relaxed)) {
    statusLabel->setText(QString("%1...  %2 s")
                             .arg(stage)
                             .arg(elapsedSeconds, 0, 'f', 1));
  }
}

void MainWindow::synthesisFinished() {
  generationUiTimer->stop();
  const double generationSeconds = generationElapsed.isValid()
      ? generationElapsed.elapsed() / 1000.0
      : 0.0;

  setBusy(false);
  const SynthesisResult result = watcher.result();
  activeCancelFlag.reset();

  if (result.canceled) {
    RuntimeLog::write(QString("Conversion canceled after %1 s").arg(generationSeconds, 0, 'f', 2));
    RuntimeLog::setStage("Idle after canceled conversion");
    generationProgress->setRange(0, 100);
    generationProgress->setFormat("%p%");
    if (generatedPcm16.isEmpty()) {
      conversionTimeLabel->setText(QString("Conversion: %1 s (canceled)")
                                       .arg(generationSeconds, 0, 'f', 2));
    }
    statusLabel->setText("Conversion canceled.");
    updateAudioUi();
    updateControls();
    return;
  }

  if (!result.ok) {
    RuntimeLog::write(QString("Conversion failed after %1 s: %2")
                          .arg(generationSeconds, 0, 'f', 2)
                          .arg(result.message));
    RuntimeLog::setStage("Idle after failed conversion");
    generationProgress->setRange(0, 100);
    generationProgress->setFormat("%p%");
    if (generatedPcm16.isEmpty()) {
      conversionTimeLabel->setText(QString("Conversion: %1 s (failed)")
                                       .arg(generationSeconds, 0, 'f', 2));
    }
    statusLabel->setText("Conversion failed.");
    QMessageBox::critical(this, "FlyingWaves TTS Pro", result.message);
    updateControls();
    return;
  }

  RuntimeLog::write(QString("Conversion completed in %1 s; audio=%2; backend=%3")
                        .arg(generationSeconds, 0, 'f', 2)
                        .arg(formatTime(result.pcm16.size() / 2.0 / result.sampleRate))
                        .arg(result.backendName));
  RuntimeLog::setStage("Idle after successful conversion");

  stopPlayback(true);
  generatedPcm16 = result.pcm16;
  generatedSampleRate = result.sampleRate;
  playbackPositionSample = 0;
  lastConversionSeconds = generationSeconds;
  waveformWidget->setAudio(generatedPcm16, generatedSampleRate);
  generationProgress->setRange(0, 100);
  generationProgress->setValue(100);
  generationProgress->setFormat("%p%");

  QString status = QString("Converted in %1 s — audio %2 — %3 Hz mono")
                       .arg(generationSeconds, 0, 'f', 2)
                       .arg(formatTime(totalAudioSeconds()))
                       .arg(generatedSampleRate);
  if (!result.backendName.isEmpty()) {
    status += QString(" — %1").arg(result.backendName);
  }
  statusLabel->setText(status);
  updateAudioUi();
  updateControls();

  if (autoPlaybackCheckBox->isChecked()) {
    playOrPauseBuffer();
  }
}

void MainWindow::playOrPauseBuffer() {
  if (generatedPcm16.isEmpty() || generatedSampleRate <= 0) return;

  if (waveOutHandle == nullptr) {
    if (playbackPositionSample >= totalAudioSamples()) {
      playbackPositionSample = 0;
    }
    startPlaybackAt(playbackPositionSample);
    return;
  }

  MMRESULT code = MMSYSERR_NOERROR;
  if (playbackPaused) {
    code = waveOutRestart(waveOutHandle);
    if (code == MMSYSERR_NOERROR) {
      playbackPaused = false;
      statusLabel->setText("Playing...");
    }
  } else {
    code = waveOutPause(waveOutHandle);
    if (code == MMSYSERR_NOERROR) {
      playbackPaused = true;
      statusLabel->setText("Playback paused.");
    }
  }

  if (code != MMSYSERR_NOERROR) {
    QMessageBox::critical(this, "FlyingWaves TTS Pro", waveOutErrorText(code));
  }
  updateAudioUi();
  updateControls();
}

QString MainWindow::waveOutErrorText(MMRESULT code) const {
  wchar_t message[MAXERRORLENGTH]{};
  if (waveOutGetErrorTextW(code, message, MAXERRORLENGTH) == MMSYSERR_NOERROR) {
    return QString("Windows audio error: %1").arg(QString::fromWCharArray(message));
  }
  return QString("Windows audio error code %1.").arg(static_cast<unsigned int>(code));
}

void MainWindow::startPlaybackAt(qint64 sampleIndex) {
  if (generatedPcm16.isEmpty() || generatedSampleRate <= 0) return;

  const qint64 total = totalAudioSamples();
  sampleIndex = std::clamp<qint64>(sampleIndex, 0, total);
  if (sampleIndex >= total) sampleIndex = 0;

  stopPlayback(false);
  stopSpeakPlayback(true);
  if (microphoneRecorder != nullptr && microphoneRecorder->isRecording()) {
    stopSpeakRecording();
  }
  playbackPositionSample = sampleIndex;
  playbackStartSample = sampleIndex;

  WAVEFORMATEX format{};
  format.wFormatTag = WAVE_FORMAT_PCM;
  format.nChannels = 1;
  format.nSamplesPerSec = static_cast<DWORD>(generatedSampleRate);
  format.wBitsPerSample = 16;
  format.nBlockAlign = static_cast<WORD>(format.nChannels * format.wBitsPerSample / 8);
  format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
  format.cbSize = 0;

  MMRESULT code = waveOutOpen(
      &waveOutHandle, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL);
  if (code != MMSYSERR_NOERROR) {
    waveOutHandle = nullptr;
    QMessageBox::critical(this, "FlyingWaves TTS Pro", waveOutErrorText(code));
    return;
  }

  waveHeader = {};
  const qint64 byteOffset = sampleIndex * static_cast<qint64>(sizeof(qint16));
  const qint64 remainingBytes = generatedPcm16.size() - byteOffset;
  waveHeader.lpData = generatedPcm16.data() + byteOffset;
  waveHeader.dwBufferLength = static_cast<DWORD>(std::min<qint64>(
      remainingBytes, std::numeric_limits<DWORD>::max()));

  code = waveOutPrepareHeader(waveOutHandle, &waveHeader, sizeof(waveHeader));
  if (code != MMSYSERR_NOERROR) {
    const QString error = waveOutErrorText(code);
    waveOutClose(waveOutHandle);
    waveOutHandle = nullptr;
    QMessageBox::critical(this, "FlyingWaves TTS Pro", error);
    return;
  }
  waveHeaderPrepared = true;

  code = waveOutWrite(waveOutHandle, &waveHeader, sizeof(waveHeader));
  if (code != MMSYSERR_NOERROR) {
    const QString error = waveOutErrorText(code);
    stopPlayback(false);
    QMessageBox::critical(this, "FlyingWaves TTS Pro", error);
    return;
  }

  playbackPaused = false;
  playbackTimer->start();
  statusLabel->setText("Playing...");
  updateAudioUi();
  updateControls();
}

void MainWindow::stopBuffer() {
  stopPlayback(true);
  if (!generatedPcm16.isEmpty()) {
    statusLabel->setText("Playback stopped.");
  }
  updateAudioUi();
  updateControls();
}

void MainWindow::stopPlayback(bool resetPosition) {
  if (playbackTimer != nullptr) playbackTimer->stop();

  if (waveOutHandle != nullptr) {
    waveOutReset(waveOutHandle);
    if (waveHeaderPrepared) {
      waveOutUnprepareHeader(waveOutHandle, &waveHeader, sizeof(waveHeader));
      waveHeaderPrepared = false;
    }
    waveOutClose(waveOutHandle);
    waveOutHandle = nullptr;
  }

  waveHeader = {};
  playbackPaused = false;
  playbackStartSample = 0;
  if (resetPosition) playbackPositionSample = 0;
}

void MainWindow::seekToRatio(double ratio) {
  if (generatedPcm16.isEmpty() || generatedSampleRate <= 0) return;
  ratio = std::clamp(ratio, 0.0, 1.0);
  const qint64 target = static_cast<qint64>(std::llround(totalAudioSamples() * ratio));
  const bool wasActive = waveOutHandle != nullptr;
  const bool wasPaused = playbackPaused;

  stopPlayback(false);
  playbackPositionSample = target;
  updateAudioUi();

  if (wasActive && target < totalAudioSamples()) {
    startPlaybackAt(target);
    if (wasPaused && waveOutHandle != nullptr) {
      if (waveOutPause(waveOutHandle) == MMSYSERR_NOERROR) {
        playbackPaused = true;
        statusLabel->setText("Playback paused.");
      }
    }
  }
  updateAudioUi();
  updateControls();
}

void MainWindow::updatePlaybackPosition() {
  if (waveOutHandle == nullptr) return;

  MMTIME time{};
  time.wType = TIME_SAMPLES;
  if (waveOutGetPosition(waveOutHandle, &time, sizeof(time)) == MMSYSERR_NOERROR &&
      time.wType == TIME_SAMPLES) {
    playbackPositionSample = std::min<qint64>(
        totalAudioSamples(), playbackStartSample + static_cast<qint64>(time.u.sample));
  }

  if ((waveHeader.dwFlags & WHDR_DONE) != 0) {
    playbackPositionSample = totalAudioSamples();
    stopPlayback(false);
    statusLabel->setText("Playback finished.");
    updateAudioUi();
    updateControls();
    return;
  }

  updateAudioUi();
}

qint64 MainWindow::totalAudioSamples() const {
  return generatedPcm16.size() / static_cast<qint64>(sizeof(qint16));
}

double MainWindow::totalAudioSeconds() const {
  if (generatedSampleRate <= 0) return 0.0;
  return totalAudioSamples() / static_cast<double>(generatedSampleRate);
}

QString MainWindow::formatTime(double seconds) {
  if (!std::isfinite(seconds) || seconds < 0.0) seconds = 0.0;
  const int totalSeconds = static_cast<int>(std::floor(seconds + 0.001));
  const int hours = totalSeconds / 3600;
  const int minutes = (totalSeconds % 3600) / 60;
  const int secs = totalSeconds % 60;
  if (hours > 0) {
    return QString("%1:%2:%3")
        .arg(hours)
        .arg(minutes, 2, 10, QChar('0'))
        .arg(secs, 2, 10, QChar('0'));
  }
  return QString("%1:%2").arg(minutes).arg(secs, 2, 10, QChar('0'));
}

void MainWindow::updateAudioUi() {
  const qint64 total = totalAudioSamples();
  const bool hasAudio = total > 0 && generatedSampleRate > 0;
  const double ratio = hasAudio
      ? std::clamp(playbackPositionSample / static_cast<double>(total), 0.0, 1.0)
      : 0.0;

  waveformWidget->setPositionRatio(ratio);
  audioDurationLabel->setText(
      hasAudio ? QString("Audio: %1").arg(formatTime(totalAudioSeconds()))
               : QString("Audio: --"));

  if (lastConversionSeconds > 0.0) {
    conversionTimeLabel->setText(
        QString("Conversion: %1 s").arg(lastConversionSeconds, 0, 'f', 2));
  } else if (!conversionTimeLabel->text().contains("failed") &&
             !conversionTimeLabel->text().contains("canceled")) {
    conversionTimeLabel->setText("Conversion: --");
  }

  if (waveOutHandle != nullptr && !playbackPaused) {
    playPauseButton->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
    playPauseButton->setToolTip("Pause");
  } else {
    playPauseButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    playPauseButton->setToolTip(playbackPaused ? "Resume" : "Play");
  }
}

void MainWindow::updateWordCount() {
  const QString text = textEdit->toPlainText();
  static const QRegularExpression wordPattern(
      QStringLiteral("[\\p{L}\\p{M}\\p{N}]+(?:['’_-][\\p{L}\\p{M}\\p{N}]+)*"));
  int count = 0;
  auto match = wordPattern.globalMatch(text);
  while (match.hasNext()) {
    match.next();
    ++count;
  }
  wordCountLabel->setText(QString("Words: %1").arg(count));
}

void MainWindow::saveAudio() {
  if (generatedPcm16.isEmpty() || generatedSampleRate <= 0) return;

  const QString defaultCodec = currentSingleAudioCodec();
  QString defaultExtension = QStringLiteral("mp3");
  if (defaultCodec == QStringLiteral("m4a")) defaultExtension = QStringLiteral("m4a");
  else if (defaultCodec == QStringLiteral("wav")) defaultExtension = QStringLiteral("wav");
  QString suggested;
  if (lastOutputPath.isEmpty()) {
    suggested = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                    .filePath(QString("FlyingWaves-output.%1").arg(defaultExtension));
  } else {
    const QFileInfo previous(lastOutputPath);
    const QString baseName = previous.completeBaseName().isEmpty()
        ? QStringLiteral("FlyingWaves-output")
        : previous.completeBaseName();
    suggested = previous.dir().filePath(
        QString("%1.%2").arg(baseName, defaultExtension));
  }

  QString selectedFilter;
  if (defaultCodec == QStringLiteral("wav")) {
    selectedFilter = QStringLiteral("WAV Audio (*.wav)");
  } else if (defaultCodec == QStringLiteral("m4a")) {
    selectedFilter = QStringLiteral("M4A AAC Audio (*.m4a)");
  } else {
    selectedFilter = QStringLiteral("MP3 Audio (*.mp3)");
  }
  QString outputPath = QFileDialog::getSaveFileName(
      this,
      "Save current audio buffer",
      suggested,
      "WAV Audio (*.wav);;MP3 Audio (*.mp3);;M4A AAC Audio (*.m4a)",
      &selectedFilter);
  if (outputPath.isEmpty()) return;

  if (QFileInfo(outputPath).suffix().isEmpty()) {
    if (selectedFilter.startsWith("WAV")) outputPath += ".wav";
    else if (selectedFilter.startsWith("M4A")) outputPath += ".m4a";
    else outputPath += ".mp3";
  }

  QString error;
  if (!AudioExporter::saveMonoPcm16(
          outputPath,
          generatedPcm16,
          generatedSampleRate,
          currentSingleAudioBitrate(),
          error)) {
    RuntimeLog::write(QString("Audio save failed: %1").arg(error));
    QMessageBox::critical(this, "FlyingWaves TTS Pro", error);
    statusLabel->setText("Audio save failed.");
    return;
  }

  lastOutputPath = outputPath;
  RuntimeLog::write(QString("Saved audio buffer: %1").arg(QDir::toNativeSeparators(outputPath)));
  statusLabel->setText(
      QString("Saved current audio buffer: %1")
          .arg(QDir::toNativeSeparators(outputPath)));
}

void MainWindow::loadTextFile() {
  const QString initialPath = lastInputPath.isEmpty()
      ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
      : lastInputPath;
  const QString path = QFileDialog::getOpenFileName(
      this,
      "Load text file",
      initialPath,
      "Text files (*.txt);;All files (*.*)");
  if (path.isEmpty()) return;

  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    RuntimeLog::write(QString("Input file open failed: %1").arg(file.errorString()));
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         QString("Could not open file: %1").arg(file.errorString()));
    return;
  }

  textEdit->setPlainText(QString::fromUtf8(file.readAll()));
  lastInputPath = path;
  RuntimeLog::write(QString("Loaded text file: %1").arg(QDir::toNativeSeparators(path)));
  tabs->setCurrentIndex(0);
  statusLabel->setText(QString("Loaded: %1").arg(QFileInfo(path).fileName()));
}

bool MainWindow::applyTtsTaskSettings(const QString &text,
                                      const QString &engine,
                                      const QString &languageCode,
                                      const QString &voiceId,
                                      const QString &modelName,
                                      const QString &zipVoiceReferenceAudioPath,
                                      const QString &zipVoiceReferenceText,
                                      int backend,
                                      double speed,
                                      QString *warning) {
  QStringList missing;

  QString displayModelName = modelName;
  if (displayModelName == QStringLiteral("ZipVoice Distill INT8")) {
    displayModelName = QStringLiteral("ZipVoice INT8");
  }
  int index = modelCombo->findText(displayModelName);
  if (index >= 0) {
    modelCombo->setCurrentIndex(index);
    updateEngineUi();
  } else {
    missing.append(QString("model '%1'").arg(modelName));
  }

  const bool wantsZip = engine == "zipvoice" || modelName.startsWith("ZipVoice");
  const bool wantsKitten = engine == "kitten" || modelName.startsWith("Kitten ");
  const bool wantsPiper = engine == "piper" || modelName == QStringLiteral("Piper");
  if (wantsZip && !isZipVoiceSelected()) {
    missing.append("ZipVoice engine");
  }
  if (wantsKitten && !isKittenSelected()) {
    missing.append("KittenTTS engine");
  }
  if (wantsPiper && !isPiperSelected()) {
    missing.append("Piper engine");
  }

  index = languageCombo->findData(languageCode);
  if (index >= 0) {
    languageCombo->setCurrentIndex(index);
    refreshVoices();
  } else {
    missing.append(QString("language '%1'").arg(languageCode));
  }

  if (wantsZip) {
    zipVoiceActiveProfileId.clear();
    zipVoiceCustomAudioPath = zipVoiceReferenceAudioPath;
    zipVoiceCustomTranscript = zipVoiceReferenceText;
    zipVoiceApplyingSelection = true;
    if (zipVoiceReferenceAudioEdit != nullptr) {
      zipVoiceReferenceAudioEdit->setText(zipVoiceReferenceAudioPath);
    }
    if (zipVoiceReferenceTextEdit != nullptr) {
      zipVoiceReferenceTextEdit->setText(zipVoiceReferenceText);
    }
    zipVoiceApplyingSelection = false;
    refreshVoices();
    if (zipVoiceReferenceAudioPath.isEmpty() || !QFileInfo::exists(zipVoiceReferenceAudioPath)) {
      missing.append("ZipVoice reference WAV");
    }
    if (zipVoiceReferenceText.trimmed().isEmpty()) {
      missing.append("ZipVoice reference transcript");
    }
  } else {
    QString resolvedVoiceId = voiceId;
    // V3.2.18 initially shipped the 125-speaker fr_FR-mls-medium model.
    // Existing projects using that voice migrate to the stable single-speaker
    // fr_FR-siwis-medium replacement.
    if (wantsPiper && resolvedVoiceId == QStringLiteral("fr_FR-mls-medium")) {
      resolvedVoiceId = QStringLiteral("fr_FR-siwis-medium");
    }
    // V3.2.19_V_007 replaces the poor-quality Ruslan model with Irina.
    // Preserve existing projects by migrating the retired Russian voice ID.
    if (wantsPiper && resolvedVoiceId == QStringLiteral("ru_RU-ruslan-medium")) {
      resolvedVoiceId = QStringLiteral("ru_RU-irina-medium");
    }
    index = voiceCombo->findData(resolvedVoiceId, Qt::UserRole + 1);
    if (index >= 0) {
      voiceCombo->setCurrentIndex(index);
    } else {
      missing.append(QString("voice '%1'").arg(voiceId));
    }
  }

  index = backendCombo->findData((wantsZip || wantsKitten || wantsPiper)
                                     ? static_cast<int>(KOKORO_BACKEND_CPU)
                                     : backend);
  if (index >= 0) {
    backendCombo->setCurrentIndex(index);
  } else {
    missing.append(QString("hardware value %1").arg(backend));
  }


  speedSpinBox->setValue(std::clamp(speed, 0.25, 4.0));
  textEdit->setPlainText(text);

  if (warning != nullptr) *warning = missing.join(", ");
  return missing.isEmpty();
}

void MainWindow::loadQueueTaskToTts(quint64 taskId) {
  if (busy || queueRunActive || queueProcessing || queueWatcher.isRunning()) return;
  const auto it = queueTasks.constFind(taskId);
  if (it == queueTasks.constEnd()) return;
  if (it->state == QueueTaskState::Running || it->state == QueueTaskState::Canceling) return;

  QString warning;
  applyTtsTaskSettings(it->text,
                       it->engine,
                       it->languageCode,
                       it->voiceId,
                       it->modelName,
                       it->zipVoiceReferenceAudioPath,
                       it->zipVoiceReferenceText,
                       it->backend,
                       it->speed,
                       &warning);
  editingQueueTaskId = taskId;
  tabs->setCurrentIndex(0);
  setQueueButtonMode(QueueButtonMode::Update);
  if (warning.isEmpty()) {
    statusLabel->setText(QString("Editing queued task %1. Press Update Queue to save changes back to this card.")
                             .arg(queueFileName(it->sequence, it->text, currentQueueAudioCodec())));
  } else {
    statusLabel->setText(QString("Editing queued task; unavailable local setting(s): %1")
                             .arg(warning));
  }
  updateControls();
}

void MainWindow::saveProject() {
  if (queueListWidget == nullptr || queueListWidget->count() == 0) {
    QMessageBox::information(this, "FlyingWaves TTS Pro",
                             "There are no queued tasks to save as a project.");
    return;
  }

  const QString initial = lastProjectPath.isEmpty()
      ? QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
            .filePath("FlyingWaves-queue-project.fwp")
      : lastProjectPath;
  QString path = QFileDialog::getSaveFileName(
      this,
      "Save FlyingWaves queue project",
      initial,
      "FlyingWaves TTS Project (*.fwp);;JSON files (*.json)");
  if (path.isEmpty()) return;
  if (QFileInfo(path).suffix().isEmpty()) path += ".fwp";

  QJsonArray tasks;
  for (int row = 0; row < queueListWidget->count(); ++row) {
    QListWidgetItem *item = queueListWidget->item(row);
    if (item == nullptr) continue;
    const quint64 taskId = item->data(Qt::UserRole).toULongLong();
    const auto it = queueTasks.constFind(taskId);
    if (it == queueTasks.constEnd()) continue;
    const QueueTask &task = it.value();

    QJsonObject tts;
    tts.insert("text", task.text);
    tts.insert("engine", task.engine);
    tts.insert("language", task.languageCode);
    tts.insert("voice", task.voiceId);
    tts.insert("voiceName", task.voiceName);
    tts.insert("model", task.modelName);
    tts.insert("backend", task.backend);
    tts.insert("speed", task.speed);
    if (!task.modelId.isEmpty()) tts.insert("modelId", task.modelId);

    if (task.engine == "zipvoice") {
      QFile referenceFile(task.zipVoiceReferenceAudioPath);
      if (task.zipVoiceReferenceAudioPath.isEmpty() ||
          !referenceFile.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(
            this,
            "FlyingWaves TTS Pro",
            QString("Queued task %1 has an unreadable ZipVoice reference WAV.")
                .arg(row + 1));
        return;
      }
      const QByteArray referenceAudio = referenceFile.readAll();
      if (referenceAudio.isEmpty() || referenceAudio.size() > 50 * 1024 * 1024) {
        QMessageBox::warning(
            this,
            "FlyingWaves TTS Pro",
            QString("Queued task %1 has an invalid ZipVoice reference WAV.")
                .arg(row + 1));
        return;
      }
      if (task.zipVoiceReferenceText.trimmed().isEmpty()) {
        QMessageBox::warning(
            this,
            "FlyingWaves TTS Pro",
            QString("Queued task %1 has no ZipVoice reference transcript.")
                .arg(row + 1));
        return;
      }

      QJsonObject zipvoice;
      zipvoice.insert("referenceName",
                      QFileInfo(task.zipVoiceReferenceAudioPath).fileName());
      zipvoice.insert("referenceText", task.zipVoiceReferenceText);
      zipvoice.insert("referenceAudioBase64",
                      QString::fromLatin1(referenceAudio.toBase64()));
      zipvoice.insert("numSteps", 4);
      tts.insert("zipvoice", zipvoice);
    }

    tasks.append(tts);
  }

  if (tasks.isEmpty()) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         "No valid queued tasks were available to save.");
    return;
  }

  QJsonObject root;
  root.insert("schema", 3);
  root.insert("type", "FlyingWavesTTSProject");
  root.insert("applicationVersion", "3.2.20");
  root.insert("content", "queue");
  root.insert("tasks", tasks);

  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly)) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         QString("Could not save project: %1").arg(file.errorString()));
    return;
  }
  const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
  if (file.write(payload) != payload.size() || !file.commit()) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         QString("Could not finish saving project: %1").arg(file.errorString()));
    return;
  }

  lastProjectPath = path;
  saveSettings();
  statusLabel->setText(QString("Saved queue project: %1 (%2 tasks)")
                           .arg(QFileInfo(path).fileName())
                           .arg(tasks.size()));
  RuntimeLog::write(QString("Saved queued-task project: %1 | tasks=%2")
                        .arg(QDir::toNativeSeparators(path))
                        .arg(tasks.size()));
}

void MainWindow::loadProject() {
  const QString initial = lastProjectPath.isEmpty()
      ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
      : lastProjectPath;
  const QString path = QFileDialog::getOpenFileName(
      this,
      "Load FlyingWaves queue project",
      initial,
      "FlyingWaves TTS Project (*.fwp *.json);;All files (*.*)");
  if (path.isEmpty()) return;

  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         QString("Could not open project: %1").arg(file.errorString()));
    return;
  }

  QJsonParseError parseError;
  const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         QString("Invalid project file: %1").arg(parseError.errorString()));
    return;
  }

  const QJsonObject root = document.object();
  const int projectSchema = root.value("schema").toInt();
  if (root.value("type").toString() != "FlyingWavesTTSProject" ||
      (projectSchema != 1 && projectSchema != 2 && projectSchema != 3)) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         "This is not a supported FlyingWaves TTS project file.");
    return;
  }

  QJsonArray serializedTasks;
  if (projectSchema == 3) {
    serializedTasks = root.value("tasks").toArray();
  } else if (root.value("tts").isObject()) {
    // Older schema-1/schema-2 files represented one portable TTS job. Treat
    // that old job as a one-item queue so project loading is queue-only now.
    serializedTasks.append(root.value("tts").toObject());
  }

  if (serializedTasks.isEmpty()) {
    QMessageBox::warning(this, "FlyingWaves TTS Pro",
                         "This project does not contain any queued TTS tasks.");
    return;
  }

  // Project loading must restore the Task queue only. Preserve the current TTS
  // editor/selection while local model and voice paths are resolved below.
  const QString savedText = textEdit->toPlainText();
  const QString savedEngine = currentEngine();
  const QString savedLanguage = currentLanguageCode();
  const QString savedVoice = currentVoiceId();
  const QString savedModel = modelCombo->currentText();
  const QString savedZipReferencePath = isZipVoiceSelected()
      ? currentVoicePath()
      : QString();
  const QString savedZipReferenceText = isZipVoiceSelected()
      ? currentZipVoiceReferenceText()
      : QString();
  const QString savedZipProfileId = zipVoiceActiveProfileId;
  const QString savedZipCustomAudioPath = zipVoiceCustomAudioPath;
  const QString savedZipCustomTranscript = zipVoiceCustomTranscript;
  const int savedBackend = backendCombo->currentData().toInt();
  const double savedSpeed = speedSpinBox->value();

  auto materializeZipReference = [this](const QJsonObject &tts,
                                        QString &referencePath,
                                        QString &referenceText,
                                        QString &error) -> bool {
    const QJsonObject zipvoice = tts.value("zipvoice").toObject();
    referenceText = zipvoice.value("referenceText").toString();
    const QByteArray audio = QByteArray::fromBase64(
        zipvoice.value("referenceAudioBase64").toString().toLatin1());
    if (audio.isEmpty() || referenceText.trimmed().isEmpty()) {
      error = "ZipVoice task is missing its embedded reference WAV or transcript.";
      return false;
    }

    const QByteArray hash =
        QCryptographicHash::hash(audio, QCryptographicHash::Sha256)
            .toHex()
            .left(16);
    const QString referenceRoot = QDir(
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath("zipvoice-references");
    QDir().mkpath(referenceRoot);
    QString name = QFileInfo(zipvoice.value("referenceName").toString()).fileName();
    if (name.isEmpty()) name = "reference.wav";
    referencePath =
        QDir(referenceRoot).filePath(QString::fromLatin1(hash) + "_" + name);
    if (!QFileInfo::exists(referencePath)) {
      QSaveFile out(referencePath);
      if (!out.open(QIODevice::WriteOnly) ||
          out.write(audio) != audio.size() || !out.commit()) {
        error = "Could not materialize a ZipVoice reference WAV from the project.";
        return false;
      }
    }
    return true;
  };

  QVector<QueueTask> loadedTasks;
  QStringList loadErrors;
  for (int i = 0; i < serializedTasks.size(); ++i) {
    if (!serializedTasks.at(i).isObject()) {
      loadErrors.append(QString("Task %1 is not a valid object.").arg(i + 1));
      continue;
    }

    const QJsonObject tts = serializedTasks.at(i).toObject();
    const QString text = tts.value("text").toString().trimmed();
    QString engine = tts.value("engine").toString(QStringLiteral("kokoro"));
    const QString language = tts.value("language").toString();
    const QString voice = tts.value("voice").toString();
    const QString savedVoiceName = tts.value("voiceName").toString().trimmed();
    const QString model = tts.value("model").toString();
    if (model.startsWith("ZipVoice")) engine = QStringLiteral("zipvoice");
    if (model.startsWith("Kitten ")) engine = QStringLiteral("kitten");
    if (model == QStringLiteral("Piper")) engine = QStringLiteral("piper");
    int backend = tts.value("backend").toInt(
        static_cast<int>(KOKORO_BACKEND_CPU));
    // V_001 test queue projects accidentally serialized Kokoro AUTO (0)
    // even though FlyingWaves exposes CPU/Vulkan as explicit task hardware.
    // Treat schema-3 Kokoro AUTO as CPU so those files remain loadable.
    if (projectSchema == 3 && engine == "kokoro" &&
        backend == static_cast<int>(KOKORO_BACKEND_AUTO)) {
      backend = static_cast<int>(KOKORO_BACKEND_CPU);
    }
    const double speed = tts.value("speed").toDouble(1.0);

    if (text.isEmpty() || language.isEmpty() || model.isEmpty() ||
        (engine != "zipvoice" && voice.isEmpty())) {
      loadErrors.append(QString("Task %1 is missing text, model, language, or voice data.")
                            .arg(i + 1));
      continue;
    }

    QString zipReferencePath;
    QString zipReferenceText;
    if (engine == "zipvoice") {
      QString zipError;
      if (!materializeZipReference(tts, zipReferencePath, zipReferenceText,
                                   zipError)) {
        loadErrors.append(QString("Task %1: %2").arg(i + 1).arg(zipError));
        continue;
      }
    }

    QString warning;
    if (!applyTtsTaskSettings(text, engine, language, voice, model,
                              zipReferencePath, zipReferenceText,
                              backend, speed, &warning)) {
      loadErrors.append(QString("Task %1: %2").arg(i + 1).arg(warning));
      continue;
    }

    QueueTask task;
    task.text = text;
    task.engine = currentEngine();
    task.languageCode = currentLanguageCode();
    task.languageName = languageCombo->currentText();
    task.voiceId = currentVoiceId();
    task.voiceName = (isZipVoiceSelected() && !savedVoiceName.isEmpty())
        ? savedVoiceName
        : voiceCombo->currentText();
    task.voicePath = currentVoicePath();
    task.modelName = modelCombo->currentText();
    task.modelPath = currentModelPath();
    task.modelId = isKittenSelected() ? currentKittenModelId() : QString();
    task.zipVoiceReferenceAudioPath =
        isZipVoiceSelected() ? currentVoicePath() : QString();
    task.zipVoiceReferenceText =
        isZipVoiceSelected() ? zipReferenceText : QString();
    task.backendName = (isZipVoiceSelected() || isKittenSelected() || isPiperSelected())
        ? QStringLiteral("CPU")
        : backendCombo->currentText();
    task.backend = (isZipVoiceSelected() || isKittenSelected() || isPiperSelected())
        ? static_cast<int>(KOKORO_BACKEND_CPU)
        : backendCombo->currentData().toInt();
    task.speed = speedSpinBox->value();
    task.state = QueueTaskState::Pending;
    task.statusText = "Queued";
    loadedTasks.append(task);
  }

  // Restore the user's editor state. CPU threads are intentionally untouched;
  // they are a global Setting and are read when a queued task actually runs.
  if (!savedModel.isEmpty()) {
    QString restoreWarning;
    applyTtsTaskSettings(savedText, savedEngine, savedLanguage, savedVoice,
                         savedModel, savedZipReferencePath,
                         savedZipReferenceText, savedBackend, savedSpeed,
                         &restoreWarning);
    if (savedEngine == QStringLiteral("zipvoice")) {
      zipVoiceCustomAudioPath = savedZipCustomAudioPath;
      zipVoiceCustomTranscript = savedZipCustomTranscript;
      zipVoiceActiveProfileId = savedZipProfileId;
      refreshVoices();
    }
  } else {
    textEdit->setPlainText(savedText);
  }

  if (!loadErrors.isEmpty() || loadedTasks.size() != serializedTasks.size()) {
    QMessageBox::warning(
        this,
        "FlyingWaves TTS Pro",
        QString("The queue project was not loaded because %1 task(s) could not be restored:\n%2")
            .arg(loadErrors.size())
            .arg(loadErrors.join("\n")));
    return;
  }

  // A project represents the queued Task list. Loading replaces the current
  // queue with the project queue; current editor text/settings remain intact.
  if (queueListWidget != nullptr) queueListWidget->clear();
  queueTasks.clear();
  nextQueueTaskId = 1;
  activeQueueTaskId = 0;
  editingQueueTaskId = 0;
  setQueueButtonMode(QueueButtonMode::Add);

  for (QueueTask &task : loadedTasks) {
    task.id = nextQueueTaskId++;
    task.sequence = 0;
    queueTasks.insert(task.id, task);
    addQueueTaskCard(task.id);
  }

  resequencePendingQueueTasks();
  refreshQueueNumbers();
  static_cast<QueueListWidget *>(queueListWidget)->relayoutCards();
  updateTaskTabTitle();
  updateQueueEmptyState();
  tabs->setCurrentIndex(1);
  // If Load Project was invoked while Task was already selected,
  // setCurrentIndex(1) emits no currentChanged signal. Refresh the
  // queue artwork explicitly so a loaded pending queue shows Start.
  updateQueueButtonForTab(1);

  lastProjectPath = path;
  saveSettings();
  updateControls();
  statusLabel->setText(QString("Loaded queue project: %1 (%2 tasks)")
                           .arg(QFileInfo(path).fileName())
                           .arg(loadedTasks.size()));
  RuntimeLog::write(QString("Loaded queued-task project: %1 | tasks=%2")
                        .arg(QDir::toNativeSeparators(path))
                        .arg(loadedTasks.size()));
}

void MainWindow::applyZipVoiceVoiceSelection() {
  if (!isZipVoiceSelected() || voiceCombo == nullptr) return;

  const QString selectedId =
      voiceCombo->currentData(kZipVoiceProfileIdRole).toString();
  if (selectedId.isEmpty() || selectedId == QString::fromLatin1(kZipVoiceCustomId)) {
    zipVoiceActiveProfileId.clear();
    return;
  }

  // Saved profiles carry their own embedded WAV + transcript.  Do not copy
  // those private values into the visible Custom Voice controls; those fields
  // always retain the user's separate one-off external WAV/transcript.
  zipVoiceActiveProfileId = selectedId;
}

void MainWindow::manageZipVoiceProfiles() {
  QDialog dialog(this);
  dialog.setWindowTitle("ZipVoice Manager");
  dialog.setMinimumSize(760, 430);

  auto *mainLayout = new QVBoxLayout(&dialog);
  mainLayout->setContentsMargins(14, 14, 14, 14);
  mainLayout->setSpacing(10);

  auto *intro = new QLabel(
      "Create reusable ZipVoice voices from a short reference WAV and its exact transcript. "
      "Choose English US, English UK, or Chinese for each voice. Saved voices appear only under their assigned TTS language. "
      "Each saved voice is stored as one private .fwvoice profile; the original external WAV is not used afterward.",
      &dialog);
  intro->setWordWrap(true);
  intro->setStyleSheet("color: #526779;");
  mainLayout->addWidget(intro);

  auto *body = new QHBoxLayout();
  body->setSpacing(12);
  mainLayout->addLayout(body, 1);

  auto *leftPanel = new QVBoxLayout();
  leftPanel->setSpacing(7);
  auto *profileList = new QListWidget(&dialog);
  profileList->setMinimumWidth(210);
  profileList->setSelectionMode(QAbstractItemView::SingleSelection);
  leftPanel->addWidget(new QLabel("Saved voices", &dialog));
  leftPanel->addWidget(profileList, 1);
  auto *leftButtons = new QHBoxLayout();
  auto *newButton = new QPushButton("  New", &dialog);
  auto *deleteButton = new QPushButton("  Delete", &dialog);
  newButton->setIcon(style()->standardIcon(QStyle::SP_FileIcon));
  deleteButton->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
  newButton->setStyleSheet(blueActionButtonStyle());
  deleteButton->setStyleSheet(redActionButtonStyle());
  leftButtons->addWidget(newButton);
  leftButtons->addWidget(deleteButton);
  leftPanel->addLayout(leftButtons);
  body->addLayout(leftPanel, 0);

  auto *rightPanel = new QVBoxLayout();
  rightPanel->setSpacing(9);
  auto *form = new QFormLayout();
  form->setHorizontalSpacing(10);
  form->setVerticalSpacing(8);
  auto *nameEdit = new QLineEdit(&dialog);
  nameEdit->setPlaceholderText("Voice profile name");
  auto *profileLanguageCombo = new QComboBox(&dialog);
  profileLanguageCombo->addItem("English US", "en-us");
  profileLanguageCombo->addItem("English UK", "en-gb");
  profileLanguageCombo->addItem("Chinese", "zh");
  profileLanguageCombo->setToolTip(
      "The saved voice appears only under this TTS language.");
  auto *audioRow = new QWidget(&dialog);
  auto *audioLayout = new QHBoxLayout(audioRow);
  audioLayout->setContentsMargins(0, 0, 0, 0);
  audioLayout->setSpacing(6);
  auto *audioEdit = new QLineEdit(audioRow);
  audioEdit->setReadOnly(true);
  audioEdit->setPlaceholderText("Choose a WAV; it will be embedded into the profile");
  auto *browseButton = new QPushButton("  Browse...", audioRow);
  browseButton->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
  browseButton->setStyleSheet(blueActionButtonStyle());
  audioLayout->addWidget(audioEdit, 1);
  audioLayout->addWidget(browseButton);
  auto *transcriptEdit = new QTextEdit(&dialog);
  transcriptEdit->setPlaceholderText("Exact transcript of the reference WAV");
  transcriptEdit->setMinimumHeight(150);
  form->addRow("Name", nameEdit);
  form->addRow("Language", profileLanguageCombo);
  form->addRow("Reference WAV", audioRow);
  form->addRow("Transcript", transcriptEdit);
  rightPanel->addLayout(form, 1);

  auto *formButtons = new QHBoxLayout();
  formButtons->addStretch(1);
  auto *saveButton = new QPushButton("  Save Voice", &dialog);
  auto *closeButton = new QPushButton("  Close", &dialog);
  saveButton->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
  closeButton->setIcon(style()->standardIcon(QStyle::SP_DialogCloseButton));
  saveButton->setStyleSheet(greenActionButtonStyle());
  closeButton->setStyleSheet(blueActionButtonStyle());
  formButtons->addWidget(saveButton);
  formButtons->addWidget(closeButton);
  rightPanel->addLayout(formButtons);
  body->addLayout(rightPanel, 1);

  QVector<ZipVoiceProfile> profiles = loadZipVoiceProfiles();
  QString editingId;
  QString pendingReferencePath;
  const QString initialLanguage = normalizeZipVoiceLanguageCode(currentLanguageCode());
  int initialLanguageIndex = profileLanguageCombo->findData(
      initialLanguage.isEmpty() ? QStringLiteral("en-us") : initialLanguage);
  if (initialLanguageIndex < 0) initialLanguageIndex = 0;
  profileLanguageCombo->setCurrentIndex(initialLanguageIndex);

  auto populateList = [&]() {
    const QString keepId = editingId;
    const QSignalBlocker blocker(profileList);
    profileList->clear();
    int selectRow = -1;
    for (int i = 0; i < profiles.size(); ++i) {
      const ZipVoiceProfile &profile = profiles.at(i);
      const QString managerName = QStringLiteral("%1 (%2)")
          .arg(profile.name, zipVoiceLanguageDisplayName(profile.languageCode));
      auto *item = new QListWidgetItem(managerName, profileList);
      item->setData(Qt::UserRole, profile.id);
      if (profile.id == keepId) selectRow = i;
    }
    if (selectRow >= 0) profileList->setCurrentRow(selectRow);
  };

  auto loadEditor = [&](const QString &id) {
    editingId = id;
    pendingReferencePath.clear();
    const int profileIndex = zipVoiceProfileIndexById(profiles, id);
    if (profileIndex < 0) {
      nameEdit->clear();
      const QString preferred = normalizeZipVoiceLanguageCode(currentLanguageCode());
      int languageIndex = profileLanguageCombo->findData(
          preferred.isEmpty() ? QStringLiteral("en-us") : preferred);
      if (languageIndex < 0) languageIndex = 0;
      profileLanguageCombo->setCurrentIndex(languageIndex);
      audioEdit->clear();
      transcriptEdit->clear();
      return;
    }
    const ZipVoiceProfile &profile = profiles.at(profileIndex);
    nameEdit->setText(profile.name);
    int languageIndex = profileLanguageCombo->findData(profile.languageCode);
    if (languageIndex < 0) languageIndex = 0;
    profileLanguageCombo->setCurrentIndex(languageIndex);
    audioEdit->setText("Embedded in voice profile");
    transcriptEdit->setPlainText(profile.transcript);
  };

  connect(profileList, &QListWidget::currentRowChanged, &dialog,
          [&](int row) {
            if (row < 0 || row >= profileList->count()) return;
            QListWidgetItem *item = profileList->item(row);
            if (item != nullptr) loadEditor(item->data(Qt::UserRole).toString());
          });

  connect(newButton, &QPushButton::clicked, &dialog, [&]() {
    profileList->clearSelection();
    profileList->setCurrentRow(-1);
    editingId.clear();
    pendingReferencePath.clear();
    nameEdit->clear();
    const QString preferred = normalizeZipVoiceLanguageCode(currentLanguageCode());
    int languageIndex = profileLanguageCombo->findData(
        preferred.isEmpty() ? QStringLiteral("en-us") : preferred);
    if (languageIndex < 0) languageIndex = 0;
    profileLanguageCombo->setCurrentIndex(languageIndex);
    audioEdit->clear();
    transcriptEdit->clear();
    nameEdit->setFocus();
  });

  connect(browseButton, &QPushButton::clicked, &dialog, [&]() {
    QSettings settings;
    QString initial = settings.value("paths/zipVoiceProfileBrowseFolder").toString().trimmed();
    if (initial.isEmpty() || !QDir(initial).exists()) {
      initial = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    }
    const QString path = QFileDialog::getOpenFileName(
        &dialog, "Choose ZipVoice reference WAV", initial,
        "Wave audio (*.wav);;All files (*.*)");
    if (path.isEmpty()) return;
    pendingReferencePath = QDir::cleanPath(path);
    audioEdit->setText(pendingReferencePath);
    settings.setValue("paths/zipVoiceProfileBrowseFolder",
                      QFileInfo(pendingReferencePath).absolutePath());
  });

  connect(saveButton, &QPushButton::clicked, &dialog, [&]() {
    const QString name = nameEdit->text().trimmed();
    const QString languageCode = normalizeZipVoiceLanguageCode(
        profileLanguageCombo->currentData().toString());
    const QString transcript = transcriptEdit->toPlainText().trimmed();
    if (name.isEmpty()) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", "Enter a voice profile name.");
      return;
    }
    if (languageCode.isEmpty()) {
      QMessageBox::warning(&dialog, "ZipVoice Manager",
                           "Choose English US, English UK, or Chinese.");
      return;
    }
    if (transcript.isEmpty()) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", "Enter the exact transcript of the reference WAV.");
      return;
    }
    for (const ZipVoiceProfile &profile : std::as_const(profiles)) {
      if (profile.id != editingId &&
          profile.languageCode == languageCode &&
          profile.name.compare(name, Qt::CaseInsensitive) == 0) {
        QMessageBox::warning(
            &dialog, "ZipVoice Manager",
            QStringLiteral("A voice named '%1' already exists for %2.")
                .arg(name, zipVoiceLanguageDisplayName(languageCode)));
        return;
      }
    }

    QByteArray audio;
    QString sourcePath = pendingReferencePath;
    const int previousIndex = zipVoiceProfileIndexById(profiles, editingId);
    if (sourcePath.isEmpty() && previousIndex >= 0) {
      sourcePath = profiles.at(previousIndex).audioPath;
    }
    const QFileInfo sourceInfo(sourcePath);
    if (!sourceInfo.exists() || !sourceInfo.isFile() ||
        sourceInfo.suffix().compare("wav", Qt::CaseInsensitive) != 0) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", "Choose a readable WAV reference file.");
      return;
    }
    if (sourceInfo.size() <= 0 || sourceInfo.size() > 50LL * 1024LL * 1024LL) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", "The reference WAV must be between 1 byte and 50 MB.");
      return;
    }
    QFile source(sourceInfo.absoluteFilePath());
    if (!source.open(QIODevice::ReadOnly)) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", "Could not read the selected reference WAV.");
      return;
    }
    audio = source.readAll();

    QString profileId = editingId;
    if (profileId.isEmpty()) profileId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString storageDir = zipVoiceProfileStorageDirectory();
    if (!QDir().mkpath(storageDir)) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", "Could not create the ZipVoice voice-profile directory.");
      return;
    }
    const QString packagePath = QDir(storageDir).filePath(profileId + ".fwvoice");
    QString packageError;
    if (!writeZipVoiceProfilePackage(packagePath, profileId, name, languageCode,
                                     transcript, audio, &packageError)) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", packageError);
      return;
    }

    QString previousAudioPath;
    if (previousIndex >= 0) previousAudioPath = profiles.at(previousIndex).audioPath;
    ZipVoiceProfile saved;
    if (!readZipVoiceProfilePackage(packagePath, saved, &packageError)) {
      QMessageBox::warning(&dialog, "ZipVoice Manager", packageError);
      return;
    }
    if (previousIndex >= 0) profiles[previousIndex] = saved;
    else profiles.push_back(saved);
    editingId = profileId;
    pendingReferencePath.clear();
    saveZipVoiceProfiles(profiles);

    if (!previousAudioPath.isEmpty() && previousAudioPath != saved.audioPath) {
      bool queuedReferenceUsesOldFile = false;
      for (auto it = queueTasks.cbegin(); it != queueTasks.cend(); ++it) {
        if (QDir::cleanPath(it.value().zipVoiceReferenceAudioPath) ==
            QDir::cleanPath(previousAudioPath)) {
          queuedReferenceUsesOldFile = true;
          break;
        }
      }
      if (!queuedReferenceUsesOldFile) QFile::remove(previousAudioPath);
    }

    populateList();
    const int row = zipVoiceProfileIndexById(profiles, profileId);
    if (row >= 0) {
      profileList->setCurrentRow(row);
      loadEditor(profileId);
    }

    // Saving a profile only makes it available.  It does not silently switch
    // the main TTS editor away from the voice the user already selected.
    refreshVoices();
    saveSettings();
    updateControls();
  });

  connect(deleteButton, &QPushButton::clicked, &dialog, [&]() {
    if (editingId.isEmpty()) return;
    const int profileIndex = zipVoiceProfileIndexById(profiles, editingId);
    if (profileIndex < 0) return;
    const ZipVoiceProfile profile = profiles.at(profileIndex);
    const QMessageBox::StandardButton answer = QMessageBox::question(
        &dialog, "Delete ZipVoice voice",
        QString("Delete '%1'? This removes the saved profile from the Voice dropdown.")
            .arg(profile.name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;

    bool queuedReferenceUsesFile = false;
    for (auto it = queueTasks.cbegin(); it != queueTasks.cend(); ++it) {
      if (QDir::cleanPath(it.value().zipVoiceReferenceAudioPath) ==
          QDir::cleanPath(profile.audioPath)) {
        queuedReferenceUsesFile = true;
        break;
      }
    }
    if (!queuedReferenceUsesFile) QFile::remove(profile.audioPath);
    QFile::remove(profile.packagePath);
    const QString deletedId = profile.id;
    profiles.removeAt(profileIndex);
    saveZipVoiceProfiles(profiles);
    if (zipVoiceActiveProfileId == deletedId) zipVoiceActiveProfileId.clear();
    editingId.clear();
    pendingReferencePath.clear();
    nameEdit->clear();
    audioEdit->clear();
    transcriptEdit->clear();
    populateList();
    refreshVoices();
    saveSettings();
    updateControls();
  });

  connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::reject);

  populateList();
  if (!zipVoiceActiveProfileId.isEmpty()) {
    editingId = zipVoiceActiveProfileId;
    populateList();
    const int row = zipVoiceProfileIndexById(profiles, editingId);
    if (row >= 0) {
      profileList->setCurrentRow(row);
      loadEditor(editingId);
    }
  } else if (!profiles.isEmpty()) {
    profileList->setCurrentRow(0);
    loadEditor(profiles.first().id);
  }

  dialog.exec();
}

void MainWindow::browseZipVoiceReferenceAudio() {
  const QString current = zipVoiceReferenceAudioEdit != nullptr
      ? zipVoiceReferenceAudioEdit->text().trimmed()
      : QString();
  const QString initial = current.isEmpty()
      ? QStandardPaths::writableLocation(QStandardPaths::MusicLocation)
      : QFileInfo(current).absolutePath();
  const QString path = QFileDialog::getOpenFileName(
      this,
      "Load ZipVoice reference audio",
      initial,
      "Wave audio (*.wav);;All files (*.*)");
  if (path.isEmpty()) return;
  zipVoiceActiveProfileId.clear();
  zipVoiceCustomAudioPath = QDir::cleanPath(path);
  zipVoiceApplyingSelection = true;
  zipVoiceReferenceAudioEdit->setText(zipVoiceCustomAudioPath);
  zipVoiceReferenceTextEdit->setText(zipVoiceCustomTranscript);
  zipVoiceApplyingSelection = false;
  refreshVoices();
  invalidateBuffer();
  saveSettings();
  updateControls();
}

void MainWindow::browseQueueOutputFolder() {
  const QString current = queueOutputFolderEdit->text().trimmed();
  const QString initial = current.isEmpty() ? defaultQueueOutputFolder() : current;
  const QString folder = QFileDialog::getExistingDirectory(
      this,
      "Choose queued TTS output folder",
      initial,
      QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
  if (folder.isEmpty()) return;
  queueOutputFolderEdit->setText(QDir::cleanPath(folder));
  resequencePendingQueueTasks();
  refreshQueueNumbers();
  saveSettings();
}

void MainWindow::restoreDefaults() {
  // Restore application preferences without deleting user-created ZipVoice
  // voice profiles, which are reusable content rather than UI defaults.
  const QVector<ZipVoiceProfile> preservedZipVoiceProfiles = loadZipVoiceProfiles();
  QSettings settings;
  settings.clear();
  settings.sync();
  saveZipVoiceProfiles(preservedZipVoiceProfiles);

  const int f16Index = modelCombo->findText("Kokoro F16");
  if (f16Index >= 0) modelCombo->setCurrentIndex(f16Index);

  const int cpuIndex = backendCombo->findData(static_cast<int>(KOKORO_BACKEND_CPU));
  if (cpuIndex >= 0) backendCombo->setCurrentIndex(cpuIndex);

  const int englishIndex = languageCombo->findData("en-us");
  if (englishIndex >= 0) languageCombo->setCurrentIndex(englishIndex);
  refreshVoices();
  const int bellaIndex = voiceCombo->findData("af_bella", Qt::UserRole + 1);
  if (bellaIndex >= 0) voiceCombo->setCurrentIndex(bellaIndex);

  speedSpinBox->setValue(1.00);
  const int autoThreadsIndex = threadsCombo->findData(0);
  if (autoThreadsIndex >= 0) threadsCombo->setCurrentIndex(autoThreadsIndex);
  autoPlaybackCheckBox->setChecked(true);

  int audioIndex = singleCodecCombo->findData("mp3");
  if (audioIndex >= 0) singleCodecCombo->setCurrentIndex(audioIndex);
  audioIndex = queueCodecCombo->findData("mp3");
  if (audioIndex >= 0) queueCodecCombo->setCurrentIndex(audioIndex);
  audioIndex = singleBitrateCombo->findData(192);
  if (audioIndex >= 0) singleBitrateCombo->setCurrentIndex(audioIndex);
  audioIndex = queueBitrateCombo->findData(192);
  if (audioIndex >= 0) queueBitrateCombo->setCurrentIndex(audioIndex);
  queueOutputFolderEdit->setText(defaultQueueOutputFolder());

  const int fontIndex = ttsFontCombo->findText(QStringLiteral("Verdana"));
  if (fontIndex >= 0) ttsFontCombo->setCurrentIndex(fontIndex);
  ttsFontSizeSpin->setValue(12);
  applyTtsTextFont();

  if (microphoneRecorder != nullptr && microphoneRecorder->isRecording()) {
    microphoneRecorder->stop();
  }
  stopSpeakPlayback(true);
  speakAiPcm16.clear();
  speakAiSampleRate = 0;
  speakUserPcm16.clear();
  speakUserSampleRate = 0;
  if (speakAiWaveform != nullptr) speakAiWaveform->clearAudio();
  if (speakUserWaveform != nullptr) speakUserWaveform->clearAudio();
  if (speakAccentCombo != nullptr) speakAccentCombo->setCurrentIndex(0);
  refreshSpeakVoices();
  if (speakSpeedSpinBox != nullptr) speakSpeedSpinBox->setValue(1.00);
  if (speakBackendCombo != nullptr) {
    const int speakCpu = speakBackendCombo->findData(static_cast<int>(KOKORO_BACKEND_CPU));
    if (speakCpu >= 0) speakBackendCombo->setCurrentIndex(speakCpu);
  }
  if (speakThreadsCombo != nullptr) {
    const int speakAuto = speakThreadsCombo->findData(0);
    if (speakAuto >= 0) speakThreadsCombo->setCurrentIndex(speakAuto);
  }
  if (speakMicCombo != nullptr && speakMicCombo->count() > 0) speakMicCombo->setCurrentIndex(0);
  if (speakTextEdit != nullptr) speakTextEdit->clear();
  updateSpeakGuide();
  updateSpeakControls();
  tabs->setCurrentIndex(0);
  lastInputPath.clear();
  lastOutputPath.clear();
  lastProjectPath.clear();
  zipVoiceActiveProfileId.clear();
  zipVoiceCustomAudioPath.clear();
  zipVoiceCustomTranscript.clear();
  if (zipVoiceReferenceAudioEdit != nullptr) zipVoiceReferenceAudioEdit->clear();
  if (zipVoiceReferenceTextEdit != nullptr) zipVoiceReferenceTextEdit->clear();
  updateEngineUi();

  showMaximized();

  // Persist the clean defaults immediately so the next launch starts identically.
  saveSettings();
  statusLabel->setText("Default settings restored.");
}

void MainWindow::loadSettings() {
  QSettings settings;

  const QByteArray geometry = settings.value("window/geometry").toByteArray();
  if (!geometry.isEmpty()) {
    restoreGeometry(geometry);
  }

  const QString language = settings.value("selection/language", "en-us").toString();
  int index = languageCombo->findData(language);
  if (index >= 0) languageCombo->setCurrentIndex(index);
  refreshVoices();

  const QString voiceId = settings.value("selection/voice", "af_bella").toString();
  index = voiceCombo->findData(voiceId, Qt::UserRole + 1);
  if (index >= 0) voiceCombo->setCurrentIndex(index);

  QString modelName = settings.value("selection/model", "Kokoro F16").toString();
  if (modelName == QStringLiteral("ZipVoice Distill INT8")) {
    modelName = QStringLiteral("ZipVoice INT8");
  }
  index = modelCombo->findText(modelName);
  if (index >= 0) modelCombo->setCurrentIndex(index);
  zipVoiceCustomAudioPath =
      settings.value("zipvoice/referenceAudioPath").toString();
  zipVoiceCustomTranscript =
      settings.value("zipvoice/referenceText").toString();
  zipVoiceActiveProfileId =
      settings.value("zipvoice/activeProfileId").toString();
  zipVoiceApplyingSelection = true;
  if (zipVoiceReferenceAudioEdit != nullptr) {
    zipVoiceReferenceAudioEdit->setText(zipVoiceCustomAudioPath);
  }
  if (zipVoiceReferenceTextEdit != nullptr) {
    zipVoiceReferenceTextEdit->setText(zipVoiceCustomTranscript);
  }
  zipVoiceApplyingSelection = false;
  updateEngineUi();
  // The active engine may own a different language list (Piper has its own
  // selected language catalog), so restore language after engine selection.
  index = languageCombo->findData(language);
  if (index >= 0) {
    languageCombo->setCurrentIndex(index);
    refreshVoices();
  }
  // The active engine rebuilds its voice list. Re-apply the saved voice after
  // model/engine and language selection so engine-specific voices restore
  // from the correct list.
  index = voiceCombo->findData(voiceId, Qt::UserRole + 1);
  if (index >= 0) voiceCombo->setCurrentIndex(index);

  const int backend = settings.value(
      "selection/backend", static_cast<int>(KOKORO_BACKEND_CPU)).toInt();
  index = backendCombo->findData(backend);
  if (index >= 0) backendCombo->setCurrentIndex(index);

  const int threads = settings.value("settings/threads", 0).toInt();
  index = threadsCombo->findData(threads);
  if (index >= 0) threadsCombo->setCurrentIndex(index);

  speedSpinBox->setValue(settings.value("settings/speed", 1.0).toDouble());
  autoPlaybackCheckBox->setChecked(settings.value("settings/autoPlayback", true).toBool());
  const QString defaultFontFamily = QStringLiteral("Verdana");
  const QString fontFamily = settings.value("settings/ttsFontFamily", defaultFontFamily).toString();
  index = ttsFontCombo->findText(fontFamily);
  if (index < 0) index = ttsFontCombo->findText(defaultFontFamily);
  if (index >= 0) ttsFontCombo->setCurrentIndex(index);
  const int defaultFontSize = 12;
  ttsFontSizeSpin->setValue(std::clamp(
      settings.value("settings/ttsFontSize", defaultFontSize).toInt(), 8, 48));
  applyTtsTextFont();

  index = singleCodecCombo->findData(
      settings.value("audio/singleCodec", "mp3").toString().toLower());
  if (index < 0) index = singleCodecCombo->findData("mp3");
  if (index >= 0) singleCodecCombo->setCurrentIndex(index);
  index = queueCodecCombo->findData(
      settings.value("audio/queueCodec", "mp3").toString().toLower());
  if (index < 0) index = queueCodecCombo->findData("mp3");
  if (index >= 0) queueCodecCombo->setCurrentIndex(index);
  index = singleBitrateCombo->findData(
      settings.value("audio/singleBitrateKbps", 192).toInt());
  if (index < 0) index = singleBitrateCombo->findData(192);
  if (index >= 0) singleBitrateCombo->setCurrentIndex(index);
  index = queueBitrateCombo->findData(
      settings.value("audio/queueBitrateKbps", 192).toInt());
  if (index < 0) index = queueBitrateCombo->findData(192);
  if (index >= 0) queueBitrateCombo->setCurrentIndex(index);
  const QString queueFolder = settings.value(
      "audio/queueOutputFolder", defaultQueueOutputFolder()).toString().trimmed();
  queueOutputFolderEdit->setText(
      queueFolder.isEmpty() ? defaultQueueOutputFolder() : queueFolder);

  if (speakAccentCombo != nullptr) {
    const int savedAccent = std::clamp(
        settings.value("speak/accent", settings.value("ipa/accent", 0)).toInt(),
        0, std::max(0, speakAccentCombo->count() - 1));
    const QSignalBlocker blocker(speakAccentCombo);
    speakAccentCombo->setCurrentIndex(savedAccent);
  }
  refreshSpeakVoices();
  if (speakVoiceCombo != nullptr) {
    const QString savedSpeakVoice = settings.value("speak/voiceKey", "kokoro|af_kore").toString();
    const int speakVoiceIndex = speakVoiceCombo->findData(savedSpeakVoice, kSpeakKeyRole);
    if (speakVoiceIndex >= 0) {
      const QSignalBlocker blocker(speakVoiceCombo);
      speakVoiceCombo->setCurrentIndex(speakVoiceIndex);
    }
  }
  if (speakSpeedSpinBox != nullptr) {
    const double value = std::clamp(settings.value("speak/speed", 1.0).toDouble(), 0.25, 4.0);
    const QSignalBlocker spinBlocker(speakSpeedSpinBox);
    const QSignalBlocker sliderBlocker(speakSpeedSlider);
    speakSpeedSpinBox->setValue(value);
    speakSpeedSlider->setValue(static_cast<int>(std::lround(value * 100.0)));
  }
  if (speakBackendCombo != nullptr) {
    const int savedBackend = settings.value(
        "speak/backend", static_cast<int>(KOKORO_BACKEND_CPU)).toInt();
    const int speakBackendIndex = speakBackendCombo->findData(savedBackend);
    if (speakBackendIndex >= 0) {
      const QSignalBlocker blocker(speakBackendCombo);
      speakBackendCombo->setCurrentIndex(speakBackendIndex);
    }
  }
  if (speakThreadsCombo != nullptr) {
    const int savedSpeakThreads = settings.value("speak/threads", 0).toInt();
    const int speakThreadsIndex = speakThreadsCombo->findData(savedSpeakThreads);
    if (speakThreadsIndex >= 0) {
      const QSignalBlocker blocker(speakThreadsCombo);
      speakThreadsCombo->setCurrentIndex(speakThreadsIndex);
    }
  }
  if (speakMicCombo != nullptr) {
    const int savedMicId = settings.value("speak/microphone", -1).toInt();
    const int speakMicIndex = speakMicCombo->findData(savedMicId);
    if (speakMicIndex >= 0) {
      const QSignalBlocker blocker(speakMicCombo);
      speakMicCombo->setCurrentIndex(speakMicIndex);
    }
  }
  updateSpeakGuide();
  updateSpeakControls();

  int savedTab = settings.value("window/tab", 0).toInt();
  const int tabSchema = settings.value("window/tabSchema", 1).toInt();
  if (tabSchema < 2) {
    // V32: TTS=0, IPA=1, Speak=2, Setting=3, About=4.
    if (savedTab == 2) savedTab = 0;
    else if (savedTab >= 3) --savedTab;
  }
  if (tabSchema < 3 && savedTab >= 1) {
    // V3.2.1: TTS=0, IPA=1, Setting=2, About=3.
    // V3.2.2 inserts Task at index 1.
    ++savedTab;
  }
  tabs->setCurrentIndex(std::clamp(savedTab, 0, tabs->count() - 1));
  lastInputPath = settings.value("paths/inputFile").toString();
  lastOutputPath = settings.value("paths/outputFile").toString();
  lastProjectPath = settings.value("paths/projectFile").toString();
}

void MainWindow::saveSettings() const {
  QSettings settings;
  settings.setValue("window/geometry", saveGeometry());
  settings.setValue("window/tab", tabs->currentIndex());
  settings.setValue("window/tabSchema", 3);
  settings.setValue("selection/language", currentLanguageCode());
  settings.setValue("selection/voice", currentVoiceId());
  settings.setValue("selection/model", modelCombo->currentText());
  settings.setValue("selection/backend", backendCombo->currentData());
  settings.setValue("settings/threads", currentThreadCount());
  settings.setValue("settings/speed", speedSpinBox->value());
  settings.setValue("zipvoice/referenceAudioPath", zipVoiceCustomAudioPath);
  settings.setValue("zipvoice/referenceText", zipVoiceCustomTranscript);
  settings.setValue("zipvoice/activeProfileId", zipVoiceActiveProfileId);
  settings.setValue("settings/autoPlayback", autoPlaybackCheckBox->isChecked());
  settings.setValue("settings/ttsFontFamily", ttsFontCombo->currentText());
  settings.setValue("settings/ttsFontSize", ttsFontSizeSpin->value());
  settings.setValue("audio/singleCodec", currentSingleAudioCodec());
  settings.setValue("audio/singleBitrateKbps", currentSingleAudioBitrate());
  settings.setValue("audio/queueCodec", currentQueueAudioCodec());
  settings.setValue("audio/queueBitrateKbps", currentQueueAudioBitrate());
  settings.setValue("audio/queueOutputFolder", queueOutputFolderEdit->text().trimmed());
  if (speakAccentCombo != nullptr) settings.setValue("speak/accent", speakAccentCombo->currentIndex());
  if (speakVoiceCombo != nullptr) settings.setValue("speak/voiceKey", speakVoiceCombo->currentData(kSpeakKeyRole));
  if (speakSpeedSpinBox != nullptr) settings.setValue("speak/speed", speakSpeedSpinBox->value());
  if (speakBackendCombo != nullptr) settings.setValue("speak/backend", speakBackendCombo->currentData());
  if (speakThreadsCombo != nullptr) settings.setValue("speak/threads", speakThreadsCombo->currentData());
  if (speakMicCombo != nullptr) settings.setValue("speak/microphone", speakMicCombo->currentData());
  settings.remove("ipa/accent");
  settings.setValue("paths/inputFile", lastInputPath);
  settings.setValue("paths/outputFile", lastOutputPath);
  settings.setValue("paths/projectFile", lastProjectPath);
  settings.sync();
}


void MainWindow::applyTtsTextFont() {
  if (!textEdit || !ttsFontCombo || !ttsFontSizeSpin) return;
  const QString family = ttsFontCombo->currentText().trimmed();
  QFont font(family.isEmpty() ? QApplication::font().family() : family);
  font.setPointSize(ttsFontSizeSpin->value());
  textEdit->setFont(font);
  textEdit->document()->setDefaultFont(font);

  QTextCursor cursor(textEdit->document());
  cursor.select(QTextCursor::Document);
  QTextCharFormat format;
  format.setFont(font);
  cursor.mergeCharFormat(format);
}

void MainWindow::setBusy(bool value) {
  busy = value;
  updateConvertButtonAppearance();
  updateControls();
}

void MainWindow::updateConvertButtonAppearance() {
  if (!convertButton) return;
  convertButton->setToolTip(busy
      ? QStringLiteral("Cancel current direct conversion")
      : QStringLiteral("Convert current TTS text directly to the audio buffer"));
}

void MainWindow::setQueueButtonMode(QueueButtonMode mode) {
  if (queueButton == nullptr) return;
  queueButtonMode = mode;
  const QString resourceRoot = findResourcesDirectory();
  QString iconPath;
  switch (mode) {
    case QueueButtonMode::Add:
      iconPath = QDir(resourceRoot).filePath("ui/Que_Add_Button.png");
      queueButton->setToolTip("Add the current TTS text and synthesis settings to the queue");
      break;
    case QueueButtonMode::Update:
      iconPath = QDir(resourceRoot).filePath("ui/Que_Update_Button.png");
      queueButton->setToolTip("Update the opened queue card with the current TTS text and synthesis settings");
      break;
    case QueueButtonMode::Start:
      iconPath = QDir(resourceRoot).filePath("ui/Que_start_button.png");
      queueButton->setToolTip("Start pending queued TTS tasks in the current Task order");
      break;
    case QueueButtonMode::Stop:
      iconPath = QDir(resourceRoot).filePath("ui/Que_stop_button.png");
      queueButton->setToolTip("Stop the queue and attempt to cancel the current task");
      break;
  }
  if (QFileInfo::exists(iconPath)) queueButton->setIcon(QIcon(iconPath));
}

void MainWindow::updateQueueButtonForTab(int tabIndex) {
  if (queueButton == nullptr) return;
  if (tabIndex == 0) {
    setQueueButtonMode(editingQueueTaskId != 0
        ? QueueButtonMode::Update
        : QueueButtonMode::Add);
  } else if (tabIndex == 1) {
    setQueueButtonMode(queueRunActive || queueProcessing || queueWatcher.isRunning()
        ? QueueButtonMode::Stop
        : QueueButtonMode::Start);
  }
  // On IPA/Setting/About, keep whichever Add/Update/Start artwork was last
  // active and simply grey the button out through updateControls().
  updateControls();
}

void MainWindow::updateControls() {
  const bool hasBuffer = !generatedPcm16.isEmpty() && generatedSampleRate > 0;
  const bool isActivePlayback = waveOutHandle != nullptr;

  const bool queueActive = queueRunActive || queueProcessing || queueWatcher.isRunning();
  const int currentTab = tabs != nullptr ? tabs->currentIndex() : 0;

  // Direct Convert and queued synthesis are intentionally separate operations.
  const bool hasTtsText = textEdit != nullptr && !textEdit->toPlainText().trimmed().isEmpty();
  convertButton->setEnabled(busy || (!queueActive && hasTtsText));
  if (currentTab == 0) {
    queueButton->setEnabled(!busy && !queueActive && hasTtsText);
  } else if (currentTab == 1) {
    queueButton->setEnabled(!busy &&
        ((queueActive && !queueStopRequested) || (!queueActive && hasPendingQueueTasks())));
  } else {
    queueButton->setEnabled(false);
  }
  if (taskStartStopButton != nullptr) {
    taskStartStopButton->setText(queueActive ? "  Stop Queue" : "  Start Queue");
    taskStartStopButton->setIcon(style()->standardIcon(
        queueActive ? QStyle::SP_MediaStop : QStyle::SP_MediaPlay));
    taskStartStopButton->setStyleSheet(
        queueActive ? redActionButtonStyle() : greenActionButtonStyle());
    taskStartStopButton->setEnabled(!busy &&
        ((queueActive && !queueStopRequested) || (!queueActive && hasPendingQueueTasks())));
  }
  if (taskClearAllButton != nullptr) {
    taskClearAllButton->setEnabled(!busy && !queueActive &&
        queueListWidget != nullptr && queueListWidget->count() > 0);
  }
  if (taskLoadProjectButton != nullptr) {
    taskLoadProjectButton->setEnabled(!busy && !queueActive);
  }
  if (taskSaveProjectButton != nullptr) {
    taskSaveProjectButton->setEnabled(!busy && !queueActive &&
        queueListWidget != nullptr && queueListWidget->count() > 0);
  }
  saveButton->setEnabled(hasBuffer);
  playPauseButton->setEnabled(hasBuffer);
  stopButton->setEnabled(hasBuffer && isActivePlayback);
  waveformWidget->setEnabled(hasBuffer);
  refreshButton->setEnabled(!busy && !queueActive);
  restoreDefaultsButton->setEnabled(!busy && !queueActive);
  queueCodecCombo->setEnabled(!queueActive);
  queueBitrateCombo->setEnabled(!queueActive && currentQueueAudioCodec() != QStringLiteral("wav"));
  queueOutputFolderEdit->setEnabled(!queueActive);
  queueOutputFolderBrowseButton->setEnabled(!queueActive);
  if (queueListWidget != nullptr) {
    static_cast<QueueListWidget *>(queueListWidget)->setCardDragEnabled(
        !busy && !queueActive);
  }

  languageCombo->setEnabled(!busy);
  voiceCombo->setEnabled(!busy && (!isZipVoiceSelected() || !queueActive));
  modelCombo->setEnabled(!busy);
  backendCombo->setEnabled(!busy && !isZipVoiceSelected() && !isKittenSelected() && !isPiperSelected());
  if (zipVoiceReferenceAudioEdit != nullptr) zipVoiceReferenceAudioEdit->setEnabled(!busy && !queueActive && isZipVoiceSelected());
  if (zipVoiceReferenceTextEdit != nullptr) zipVoiceReferenceTextEdit->setEnabled(!busy && !queueActive && isZipVoiceSelected());
  if (zipVoiceReferenceBrowseButton != nullptr) zipVoiceReferenceBrowseButton->setEnabled(!busy && !queueActive && isZipVoiceSelected());
  if (zipVoiceProfileManagerButton != nullptr) zipVoiceProfileManagerButton->setEnabled(!busy && !queueActive && isZipVoiceSelected());
  speedSlider->setEnabled(!busy);
  speedSpinBox->setEnabled(!busy);
  speedDefaultButton->setEnabled(!busy);
  threadsCombo->setEnabled(!busy && !isKittenSelected() && !isPiperSelected());
  ttsFontCombo->setEnabled(!busy);
  ttsFontSizeSpin->setEnabled(!busy);
  textEdit->setEnabled(!busy);

  updateConvertButtonAppearance();
  updateAudioUi();
}
