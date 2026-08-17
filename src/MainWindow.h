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

#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QHash>
#include <QMainWindow>
#include <QString>
#include <QStringList>

#include "TtsSynthesis.h"

#include <atomic>
#include <memory>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

class IpaConverter;
class MicrophoneRecorder;
class WaveformWidget;
class QCheckBox;
class QCloseEvent;
class QEvent;
class QComboBox;
class QGroupBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QProgressBar;
class QPushButton;
class QSlider;
class QSpinBox;
class QTabWidget;
class QToolButton;
class QTextEdit;
class QTimer;

template <typename T>
class QPromise;

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

protected:
  void closeEvent(QCloseEvent *event) override;
  bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
  void convertOrCancel();
  void handleQueueButton();
  void queueCurrentTask();
  void updateQueueTaskFromTts();
  void loadProject();
  void saveProject();
  void synthesisFinished();
  void queueSynthesisFinished();
  void playOrPauseBuffer();
  void stopBuffer();
  void saveAudio();
  void loadTextFile();
  void refreshResources();
  void restoreDefaults();
  void browseQueueOutputFolder();
  void browseZipVoiceReferenceAudio();
  void manageZipVoiceProfiles();

private:
  enum class QueueButtonMode {
    Add,
    Update,
    Start,
    Stop
  };

  QString findResourcesDirectory() const;
  QString findModelsDirectory() const;
  QString findVoicesDirectory() const;
  QString findChinesePhonemizerPython() const;
  QString findChinesePhonemizerScript() const;
  QString findJapanesePhonemizerPython() const;
  QString findJapanesePhonemizerScript() const;
  QString findZipVoiceRuntime() const;
  QString findZipVoiceModelDirectory() const;
  QString findZipVoiceVocoder() const;
  QString findKittenPython() const;
  QString findKittenWorkerScript() const;
  QString findKittenModelCacheDirectory() const;
  QString findPiperPython() const;
  QString findPiperWorkerScript() const;
  QString findPiperVoicesDirectory() const;
  QString currentEngine() const;
  bool isZipVoiceSelected() const;
  bool isKittenSelected() const;
  bool isPiperSelected() const;
  QString currentKittenModelId() const;
  QString currentLanguageCode() const;
  QString currentModelPath() const;
  QString currentVoicePath() const;
  QString currentZipVoiceReferenceText() const;
  QString currentVoiceId() const;
  int currentThreadCount() const;
  QString currentSingleAudioCodec() const;
  int currentSingleAudioBitrate() const;
  QString currentQueueAudioCodec() const;
  int currentQueueAudioBitrate() const;
  QString defaultQueueOutputFolder() const;
  QString queueFileBaseName(const QString &text) const;
  QString queueFileName(int sequence, const QString &text, const QString &codec) const;
  int nextQueueSequence() const;
  void resequencePendingQueueTasks();

  void refreshModels();
  void refreshLanguageChoices();
  void refreshVoices();
  void applyZipVoiceVoiceSelection();
  void updateEngineUi();
  bool validateReady(QString &error) const;
  void invalidateBuffer();
  void generateAudio();
  void requestCancel();
  void startPlaybackAt(qint64 sampleIndex);
  void stopPlayback(bool resetPosition = true);
  void seekToRatio(double ratio);
  void updatePlaybackPosition();
  qint64 totalAudioSamples() const;
  double totalAudioSeconds() const;
  static QString formatTime(double seconds);
  QString waveOutErrorText(MMRESULT code) const;
  void updateControls();
  void setBusy(bool busy);
  void updateGenerationUi();
  void updateWordCount();
  void updateAudioUi();
  void updateConvertButtonAppearance();
  void updateQueueButtonForTab(int tabIndex);
  void setQueueButtonMode(QueueButtonMode mode);
  void updateTaskTabTitle();
  void updateQueueEmptyState();
  void refreshQueueNumbers();
  void resetTaskProgress();
  void updateTaskProgressTime(bool final = false);
  bool hasPendingQueueTasks() const;
  void clearQueuedTasks();
  void startQueuedTasks();
  void stopQueuedTasks();
  void startNextQueuedTask();
  void refreshQueueItem(quint64 taskId);
  void addQueueTaskCard(quint64 taskId);
  void loadQueueTaskToTts(quint64 taskId);
  bool applyTtsTaskSettings(const QString &text,
                            const QString &engine,
                            const QString &languageCode,
                            const QString &voiceId,
                            const QString &modelName,
                            const QString &zipVoiceReferenceAudioPath,
                            const QString &zipVoiceReferenceText,
                            int backend,
                            double speed,
                            QString *warning = nullptr);
  void removeQueueTask(quint64 taskId);
  QListWidgetItem *queueItemForId(quint64 taskId) const;
  void loadSettings();
  void saveSettings() const;
  void applyTtsTextFont();
  void refreshSpeakVoices();
  void refreshSpeakMicrophones();
  void updateSpeakGuide();
  QString convertMandarinToPinyin(const QString &text, QString &error) const;
  QString convertJapaneseToRomaji(const QString &text, QString &error) const;
  void generateSpeakAi();
  void speakAiFinished();
  void startSpeakRecording();
  void stopSpeakRecording();
  void updateSpeakRecordingWaveform();
  void playSpeakAi();
  void playSpeakUser();
  void stopSpeakAi();
  void stopSpeakUser();
  void saveSpeakAi();
  void saveSpeakUser();
  void saveSpeakAudio(const QByteArray &pcm16,
                      int sampleRate,
                      const QString &suggestedBaseName);
  void playSpeakAudio(const QByteArray &pcm16,
                      int sampleRate,
                      WaveformWidget *waveform,
                      double startRatio = 0.0);
  void stopSpeakPlayback(bool resetPosition = true);
  void updateSpeakPlaybackPosition();
  void updateSpeakControls();
  int currentSpeakThreadCount() const;
  int currentSpeakBackend() const;
  QString currentSpeakAccentCode() const;
  static QStringList voicePrefixesForLanguage(const QString &languageCode);
  static QString voiceDisplayName(const QString &voiceId,
                                  const QString &languageCode);
  static QStringList voiceOrderForLanguage(const QString &languageCode);

  QTextEdit *textEdit = nullptr;
  QComboBox *languageCombo = nullptr;
  QComboBox *voiceCombo = nullptr;
  QComboBox *modelCombo = nullptr;
  QComboBox *backendCombo = nullptr;
  QGroupBox *zipVoiceReferenceBox = nullptr;
  QLineEdit *zipVoiceReferenceAudioEdit = nullptr;
  QLineEdit *zipVoiceReferenceTextEdit = nullptr;
  QPushButton *zipVoiceReferenceBrowseButton = nullptr;
  QToolButton *zipVoiceProfileManagerButton = nullptr;
  QString zipVoiceActiveProfileId;
  QString zipVoiceCustomAudioPath;
  QString zipVoiceCustomTranscript;
  bool zipVoiceApplyingSelection = false;
  QLabel *languageCountLabel = nullptr;
  QToolButton *convertButton = nullptr;
  QToolButton *queueButton = nullptr;
  QueueButtonMode queueButtonMode = QueueButtonMode::Add;
  quint64 editingQueueTaskId = 0;
  QPushButton *saveButton = nullptr;
  QPushButton *taskClearAllButton = nullptr;
  QPushButton *taskStartStopButton = nullptr;
  QPushButton *taskLoadProjectButton = nullptr;
  QPushButton *taskSaveProjectButton = nullptr;

  QSlider *speedSlider = nullptr;
  QDoubleSpinBox *speedSpinBox = nullptr;
  QPushButton *speedDefaultButton = nullptr;
  QComboBox *threadsCombo = nullptr;
  QComboBox *ttsFontCombo = nullptr;
  QSpinBox *ttsFontSizeSpin = nullptr;
  QCheckBox *autoPlaybackCheckBox = nullptr;
  QComboBox *singleCodecCombo = nullptr;
  QComboBox *singleBitrateCombo = nullptr;
  QComboBox *queueCodecCombo = nullptr;
  QComboBox *queueBitrateCombo = nullptr;
  QLineEdit *queueOutputFolderEdit = nullptr;
  QPushButton *queueOutputFolderBrowseButton = nullptr;
  QPushButton *restoreDefaultsButton = nullptr;
  QPushButton *refreshButton = nullptr;

  QProgressBar *generationProgress = nullptr;
  QLabel *statusLabel = nullptr;
  QLabel *wordCountLabel = nullptr;
  QLabel *audioDurationLabel = nullptr;
  QLabel *conversionTimeLabel = nullptr;
  WaveformWidget *waveformWidget = nullptr;
  QPushButton *playPauseButton = nullptr;
  QPushButton *stopButton = nullptr;
  QTabWidget *tabs = nullptr;
  QListWidget *queueListWidget = nullptr;
  QLabel *queueEmptyLabel = nullptr;
  QProgressBar *taskProgress = nullptr;
  QLabel *taskElapsedLabel = nullptr;
  QLabel *taskTotalLabel = nullptr;

  QComboBox *speakAccentCombo = nullptr;
  QComboBox *speakVoiceCombo = nullptr;
  QSlider *speakSpeedSlider = nullptr;
  QDoubleSpinBox *speakSpeedSpinBox = nullptr;
  QPushButton *speakSpeedDefaultButton = nullptr;
  WaveformWidget *speakAiWaveform = nullptr;
  WaveformWidget *speakUserWaveform = nullptr;
  QComboBox *speakMicCombo = nullptr;
  QPushButton *speakRecordButton = nullptr;
  QPushButton *speakUserPlayButton = nullptr;
  QPushButton *speakUserStopButton = nullptr;
  QPushButton *speakUserSaveButton = nullptr;
  QPushButton *speakAiConvertButton = nullptr;
  QPushButton *speakAiPlayButton = nullptr;
  QPushButton *speakAiStopButton = nullptr;
  QPushButton *speakAiSaveButton = nullptr;
  QTextEdit *speakTextEdit = nullptr;
  QTextEdit *speakGuideEdit = nullptr;
  QGroupBox *speakGuideBox = nullptr;
  QLabel *speakStatusLabel = nullptr;
  QProgressBar *speakProgress = nullptr;
  QComboBox *speakBackendCombo = nullptr;
  QComboBox *speakThreadsCombo = nullptr;
  QTimer *speakGuideTimer = nullptr;
  QTimer *speakRecordUiTimer = nullptr;
  QTimer *speakPlaybackTimer = nullptr;
  std::unique_ptr<IpaConverter> ipaConverter;
  std::unique_ptr<MicrophoneRecorder> microphoneRecorder;

  QFutureWatcher<SynthesisResult> watcher;
  QFutureWatcher<SynthesisResult> speakWatcher;
  QFutureWatcher<SynthesisResult> queueWatcher;
  QByteArray speakAiPcm16;
  int speakAiSampleRate = 0;
  QByteArray speakUserPcm16;
  int speakUserSampleRate = 0;
  std::shared_ptr<std::atomic_bool> speakCancelFlag;
  HWAVEOUT speakWaveOutHandle = nullptr;
  WAVEHDR speakWaveHeader{};
  bool speakWaveHeaderPrepared = false;
  QByteArray speakPlaybackPcm16;
  WaveformWidget *speakPlaybackWaveform = nullptr;
  qint64 speakPlaybackStartSample = 0;
  qint64 speakPlaybackTotalSamples = 0;
  int speakPlaybackSampleRate = 0;

  QByteArray generatedPcm16;
  int generatedSampleRate = 0;
  bool busy = false;
  double lastConversionSeconds = 0.0;
  QString lastInputPath;
  QString lastOutputPath;
  QString lastProjectPath;
  std::shared_ptr<std::atomic_bool> activeCancelFlag;

  enum class QueueTaskState {
    Pending,
    Running,
    Completed,
    Failed,
    Canceling
  };

  struct QueueTask {
    quint64 id = 0;
    int sequence = 0;
    QString text;
    QString engine = "kokoro";
    QString languageCode;
    QString languageName;
    QString voiceId;
    QString voiceName;
    QString voicePath;
    QString modelName;
    QString modelPath;
    QString modelId;
    QString zipVoiceReferenceAudioPath;
    QString zipVoiceReferenceText;
    QString backendName;
    int backend = 0;
    double speed = 1.0;
    QueueTaskState state = QueueTaskState::Pending;
    QString statusText;
  };

  QHash<quint64, QueueTask> queueTasks;
  quint64 nextQueueTaskId = 1;
  quint64 activeQueueTaskId = 0;
  bool queueProcessing = false;
  bool queueRunActive = false;
  bool queueStopRequested = false;
  int queueRunTotalTasks = 0;
  int queueRunCompletedTasks = 0;
  std::shared_ptr<std::atomic_bool> activeQueueCancelFlag;
  QElapsedTimer queueRunElapsed;
  QTimer *queueRunUiTimer = nullptr;

  QElapsedTimer generationElapsed;
  QTimer *generationUiTimer = nullptr;
  QString workerProgressText;

  HWAVEOUT waveOutHandle = nullptr;
  WAVEHDR waveHeader{};
  bool waveHeaderPrepared = false;
  bool playbackPaused = false;
  qint64 playbackStartSample = 0;
  qint64 playbackPositionSample = 0;
  QTimer *playbackTimer = nullptr;
};
