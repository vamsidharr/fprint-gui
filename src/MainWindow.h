/*
 * SPDX-FileCopyrightText: 2026 fprint-gui contributors
 * SPDX-License-Identifier: GPL-3.0-or-later OR MPL-2.0
 *
 * Fprint GUI: main window.
 */
#pragma once

#include <QMainWindow>
#include <QPointer>

class FprintdDevice;
class HandPicker;
class QComboBox;
class QLabel;
class QListWidget;
class QMovie;
class QProgressBar;
class QPushButton;
class QTabWidget;

class MainWindow : public QMainWindow
{
  Q_OBJECT

public:
  explicit MainWindow (QWidget *parent = nullptr);

protected:
  void closeEvent (QCloseEvent *event) override;

private:
  enum Tab { DeviceTab, FingerTab, ScanTab, TestTab };
  enum class Busy { None, Enroll, Verify, Delete };

  QWidget *buildDeviceTab ();
  QWidget *buildFingerTab ();
  QWidget *buildScanTab ();
  QWidget *buildTestTab ();

  void rescan ();
  void selectDevice (int index);
  void refreshFingers ();
  void updateFingerPanel ();
  void setBusy (Busy busy);
  void showError (const QString &message);
  void setAnimationProgress (double fraction);
  void setStatusIcon (QLabel *label, const QString &icon);

  void startEnroll ();
  void stopEnroll ();
  void onEnrollStatus (const QString &result, bool done);
  void finishEnroll (bool success, const QString &message);

  void startVerify ();
  void stopVerify ();
  void onVerifyStatus (const QString &result, bool done);

  void deleteFinger ();
  void deleteAll ();

  QString nextHint ();

  /* Common */
  QTabWidget *m_tabs;
  QComboBox *m_deviceCombo;
  QPushButton *m_nextButton;
  QPointer<FprintdDevice> m_device;
  QStringList m_enrolled;
  Busy m_busy = Busy::None;
  bool m_pending = false; /* a Claim/Start or Stop/Release sequence is in flight */

  /* Device tab */
  QListWidget *m_deviceInfo;

  /* Finger tab */
  HandPicker *m_hands;
  QLabel *m_fingerName;
  QLabel *m_fingerState;
  QPushButton *m_enrollButton;
  QPushButton *m_deleteButton;
  QPushButton *m_deleteAllButton;

  /* Scan tab */
  QMovie *m_movie;
  QLabel *m_animation;
  QLabel *m_scanTitle;
  QProgressBar *m_progress;
  QLabel *m_scanIcon;
  QLabel *m_scanStatus;
  QLabel *m_scanHint;
  QLabel *m_scanCounts;
  QPushButton *m_scanButton;
  QString m_enrollFinger;
  int m_stagesDone = 0;
  int m_retries = 0;
  int m_hintIndex = 0;

  /* Test tab */
  QLabel *m_testIcon;
  QLabel *m_testStatus;
  QListWidget *m_testHistory;
  QPushButton *m_testButton;
  int m_matches = 0;
  int m_tests = 0;
};
