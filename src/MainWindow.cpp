/*
 * SPDX-FileCopyrightText: 2026 fprint-gui contributors
 * SPDX-License-Identifier: GPL-3.0-or-later OR MPL-2.0
 *
 * Fprint GUI: main window.
 *
 * Fingerprints are enrolled through fprintd, so they are used by everything
 * that authenticates with pam_fprintd (GDM login, the GNOME lock screen, ...).
 */
#include "MainWindow.h"

#include "FprintdDevice.h"
#include "HandPicker.h"

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMovie>
#include <QProgressBar>
#include <QPushButton>
#include <QTabBar>
#include <QTabWidget>
#include <QTime>
#include <QVBoxLayout>

MainWindow::MainWindow (QWidget *parent) : QMainWindow (parent)
{
  setWindowTitle (tr ("Fprint GUI %1").arg (QApplication::applicationVersion ()));
  setWindowIcon (QIcon (":/res/fprint-gui.png"));

  auto *central = new QWidget (this);
  auto *layout = new QVBoxLayout (central);

  /* Header: device selection, as in the original */
  auto *header = new QHBoxLayout;
  header->addWidget (new QLabel (tr ("Device:")));
  m_deviceCombo = new QComboBox;
  m_deviceCombo->setSizePolicy (QSizePolicy::Expanding, QSizePolicy::Fixed);
  header->addWidget (m_deviceCombo);
  auto *rescanButton = new QPushButton (tr ("Rescan"));
  header->addWidget (rescanButton);
  layout->addLayout (header);

  m_tabs = new QTabWidget;
  m_tabs->addTab (buildDeviceTab (), tr ("Device"));
  m_tabs->addTab (buildFingerTab (), tr ("Finger"));
  m_tabs->addTab (buildScanTab (), tr ("Enroll"));
  m_tabs->addTab (buildTestTab (), tr ("Test"));
  layout->addWidget (m_tabs);

  auto *buttons = new QHBoxLayout;
  buttons->addStretch ();
  m_nextButton = new QPushButton (tr ("Next"));
  auto *closeButton = new QPushButton (tr ("Close"));
  buttons->addWidget (m_nextButton);
  buttons->addWidget (closeButton);
  layout->addLayout (buttons);

  setCentralWidget (central);

  QMenu *fileMenu = menuBar ()->addMenu (tr ("&File"));
  fileMenu->addAction (tr ("E&xit"), QKeySequence::Quit, this, &QWidget::close);
  QMenu *helpMenu = menuBar ()->addMenu (tr ("&Help"));
  helpMenu->addAction (tr ("&About"), this, [this] {
    QMessageBox::about (this, tr ("About Fprint GUI"),
                        tr ("<b>Fprint GUI %1</b><p>Enroll and test fingerprints "
                            "through fprintd, so they can be used for login, screen "
                            "unlock and sudo via pam_fprintd.</p>"
                            "<p>Based on Fingerprint GUI by Wolfgang Ullrich and "
                            "Peter J. Mello.<br>License: GPL-3.0-or-later OR MPL-2.0</p>")
                        .arg (QApplication::applicationVersion ()));
  });

  connect (rescanButton, &QPushButton::clicked, this, &MainWindow::rescan);
  connect (m_deviceCombo, &QComboBox::currentIndexChanged, this, &MainWindow::selectDevice);
  connect (closeButton, &QPushButton::clicked, this, &QWidget::close);
  connect (m_nextButton, &QPushButton::clicked, this, [this] {
    m_tabs->setCurrentIndex (qMin (m_tabs->currentIndex () + 1, int (TestTab)));
  });
  connect (m_tabs, &QTabWidget::currentChanged, this, [this] (int i) {
    m_nextButton->setEnabled (i != TestTab && m_busy == Busy::None);
    if (i == ScanTab && m_busy == Busy::None && m_stagesDone == 0)
      {
        QString f = m_hands->selectedFinger ();
        m_scanTitle->setText (f.isEmpty () ? tr ("Choose a finger on the Finger tab first.")
                                           : tr ("Ready to enroll: %1").arg (fingerLabel (f)));
        m_scanButton->setEnabled (!f.isEmpty () && m_device);
        if (m_device)
          m_progress->setMaximum (qMax (1, m_device->enrollStages ()));
      }
  });

  resize (640, 470);
  rescan ();
}

/*
 * ========================
 * Tabs
 * ========================
 */

QWidget *
MainWindow::buildDeviceTab ()
{
  auto *w = new QWidget;
  auto *l = new QVBoxLayout (w);

  l->addWidget (new QLabel (tr ("Fingerprint readers available through fprintd:")));
  m_deviceInfo = new QListWidget;
  m_deviceInfo->setSelectionMode (QAbstractItemView::NoSelection);
  l->addWidget (m_deviceInfo);
  return w;
}

QWidget *
MainWindow::buildFingerTab ()
{
  auto *w = new QWidget;
  auto *l = new QVBoxLayout (w);

  l->addWidget (new QLabel (tr ("Choose a finger. Green buttons mark fingers that are already enrolled.")));

  auto *row = new QHBoxLayout;
  m_hands = new HandPicker;
  row->addWidget (m_hands, 0, Qt::AlignTop);

  auto *panel = new QVBoxLayout;
  m_fingerName = new QLabel;
  QFont f = m_fingerName->font ();
  f.setPointSizeF (f.pointSizeF () * 1.4);
  f.setBold (true);
  m_fingerName->setFont (f);
  m_fingerState = new QLabel;
  m_fingerState->setWordWrap (true);
  m_enrollButton = new QPushButton (tr ("Enroll this finger"));
  m_enrollButton->setDefault (true);
  m_deleteButton = new QPushButton (tr ("Delete this fingerprint"));
  m_deleteAllButton = new QPushButton (tr ("Delete all my fingerprints"));
  panel->addWidget (m_fingerName);
  panel->addWidget (m_fingerState);
  panel->addSpacing (12);
  panel->addWidget (m_enrollButton);
  panel->addWidget (m_deleteButton);
  panel->addStretch ();
  panel->addWidget (m_deleteAllButton);
  row->addLayout (panel, 1);
  l->addLayout (row);
  l->addStretch ();

  connect (m_hands, &HandPicker::fingerSelected, this, &MainWindow::updateFingerPanel);
  connect (m_enrollButton, &QPushButton::clicked, this, [this] {
    m_tabs->setCurrentIndex (ScanTab);
    startEnroll ();
  });
  connect (m_deleteButton, &QPushButton::clicked, this, &MainWindow::deleteFinger);
  connect (m_deleteAllButton, &QPushButton::clicked, this, &MainWindow::deleteAll);
  return w;
}

QWidget *
MainWindow::buildScanTab ()
{
  auto *w = new QWidget;
  auto *row = new QHBoxLayout (w);

  m_animation = new QLabel;
  m_animation->setFixedSize (104, 150);
  m_movie = new QMovie (":/res/Animation.gif", QByteArray (), this);
  m_animation->setMovie (m_movie);
  m_movie->setCacheMode (QMovie::CacheAll);
  setAnimationProgress (1.0);
  row->addWidget (m_animation, 0, Qt::AlignTop);

  auto *col = new QVBoxLayout;
  m_scanTitle = new QLabel;
  QFont f = m_scanTitle->font ();
  f.setBold (true);
  f.setPointSizeF (f.pointSizeF () * 1.2);
  m_scanTitle->setFont (f);
  m_progress = new QProgressBar;
  m_progress->setFormat (tr ("%v of %m areas"));
  m_progress->setValue (0);

  auto *statusRow = new QHBoxLayout;
  m_scanIcon = new QLabel;
  m_scanIcon->setFixedSize (20, 20);
  m_scanStatus = new QLabel;
  m_scanStatus->setWordWrap (true);
  QFont sf = m_scanStatus->font ();
  sf.setPointSizeF (sf.pointSizeF () * 1.1);
  m_scanStatus->setFont (sf);
  statusRow->addWidget (m_scanIcon, 0, Qt::AlignTop);
  statusRow->addWidget (m_scanStatus, 1);

  m_scanHint = new QLabel;
  m_scanHint->setWordWrap (true);
  m_scanCounts = new QLabel;
  m_scanCounts->setStyleSheet ("color: palette(mid);");
  m_scanButton = new QPushButton (tr ("Start enrollment"));

  auto *help = new QLabel (tr ("Small sensors only see part of your fingertip at a time. "
                               "Lift your finger completely after every touch and place it "
                               "on a different part each time. Touches on an area that is "
                               "already captured are not counted."));
  help->setWordWrap (true);
  help->setStyleSheet ("color: palette(mid);");

  col->addWidget (m_scanTitle);
  col->addWidget (m_progress);
  col->addSpacing (8);
  col->addLayout (statusRow);
  col->addWidget (m_scanHint);
  col->addWidget (m_scanCounts);
  col->addStretch ();
  col->addWidget (help);
  col->addWidget (m_scanButton, 0, Qt::AlignRight);
  row->addLayout (col, 1);

  connect (m_scanButton, &QPushButton::clicked, this, [this] {
    if (m_busy == Busy::Enroll)
      stopEnroll ();
    else
      startEnroll ();
  });
  return w;
}

QWidget *
MainWindow::buildTestTab ()
{
  auto *w = new QWidget;
  auto *l = new QVBoxLayout (w);

  l->addWidget (new QLabel (tr ("Check that your enrolled fingers are recognized. This uses "
                                "the same matching as login and screen unlock.")));
  auto *statusRow = new QHBoxLayout;
  m_testIcon = new QLabel;
  m_testIcon->setFixedSize (20, 20);
  m_testStatus = new QLabel (tr ("Press \"Test\" and touch the sensor."));
  QFont f = m_testStatus->font ();
  f.setPointSizeF (f.pointSizeF () * 1.2);
  m_testStatus->setFont (f);
  statusRow->addWidget (m_testIcon);
  statusRow->addWidget (m_testStatus, 1);
  l->addLayout (statusRow);

  m_testHistory = new QListWidget;
  m_testHistory->setSelectionMode (QAbstractItemView::NoSelection);
  l->addWidget (m_testHistory);

  m_testButton = new QPushButton (tr ("Test"));
  l->addWidget (m_testButton, 0, Qt::AlignRight);

  connect (m_testButton, &QPushButton::clicked, this, [this] {
    if (m_busy == Busy::Verify)
      stopVerify ();
    else
      startVerify ();
  });
  return w;
}

/*
 * ========================
 * Devices and fingers
 * ========================
 */

void
MainWindow::rescan ()
{
  if (m_busy != Busy::None)
    return;

  QString error;
  QList<QDBusObjectPath> paths = FprintdDevice::listDevices (&error);

  m_deviceCombo->blockSignals (true);
  m_deviceCombo->clear ();
  for (const QDBusObjectPath &p : paths)
    {
      FprintdDevice d (p);
      m_deviceCombo->addItem (d.name (), p.path ());
    }
  m_deviceCombo->blockSignals (false);

  if (paths.isEmpty ())
    {
      delete m_device;
      m_deviceInfo->clear ();
      m_deviceInfo->addItem (error.isEmpty ()
                             ? tr ("No fingerprint reader found. Check that the reader is "
                                   "supported by libfprint and that fprintd is installed.")
                             : error);
      m_enrolled.clear ();
      m_hands->setEnrolled ({});
      updateFingerPanel ();
      return;
    }
  selectDevice (0);
}

void
MainWindow::selectDevice (int index)
{
  if (index < 0 || m_busy != Busy::None)
    return;

  delete m_device;
  m_device = new FprintdDevice (QDBusObjectPath (m_deviceCombo->itemData (index).toString ()), this);
  connect (m_device, &FprintdDevice::enrollStatus, this, &MainWindow::onEnrollStatus);
  connect (m_device, &FprintdDevice::verifyStatus, this, &MainWindow::onVerifyStatus);
  connect (m_device, &FprintdDevice::serviceLost, this, [this] {
    const QString msg = tr ("The fingerprint service stopped unexpectedly. Please try again.");
    m_pending = false;
    if (m_busy == Busy::Enroll)
      finishEnroll (false, msg);
    else
      {
        if (m_busy == Busy::Verify)
          {
            setStatusIcon (m_testIcon, "fp-error");
            m_testStatus->setText (msg);
          }
        setBusy (Busy::None);
        refreshFingers ();
      }
  });
  connect (m_device, &FprintdDevice::fingerPresentChanged, this, [this] (bool present) {
    if (present && m_busy == Busy::Enroll)
      m_scanStatus->setText (tr ("Finger detected, hold still..."));
    else if (present && m_busy == Busy::Verify)
      m_testStatus->setText (tr ("Finger detected, hold still..."));
  });
  refreshFingers ();
}

void
MainWindow::refreshFingers ()
{
  m_deviceInfo->clear ();
  if (!m_device)
    return;

  QString error;
  m_enrolled = m_device->enrolledFingers (&error);
  m_hands->setEnrolled (m_enrolled);

  m_deviceInfo->addItem (tr ("Name: %1").arg (m_device->name ()));
  m_deviceInfo->addItem (tr ("Scan type: %1").arg (m_device->scanType () == "swipe"
                                                   ? tr ("swipe") : tr ("press")));
  m_deviceInfo->addItem (tr ("Enrollment steps: %1 (one accepted touch each)").arg (m_device->enrollStages ()));
  m_deviceInfo->addItem (tr ("fprintd object: %1").arg (m_device->path ()));
  if (!error.isEmpty ())
    m_deviceInfo->addItem (error);
  else if (m_enrolled.isEmpty ())
    m_deviceInfo->addItem (tr ("Enrolled fingers: none yet. Continue with \"Next\"."));
  else
    {
      QStringList names;
      for (const QString &f : m_enrolled)
        names << fingerLabel (f);
      m_deviceInfo->addItem (tr ("Enrolled fingers: %1").arg (names.join (", ")));
    }

  if (m_hands->selectedFinger ().isEmpty ())
    m_hands->selectFinger (m_enrolled.isEmpty () ? "right-index-finger" : m_enrolled.first ());
  updateFingerPanel ();
}

void
MainWindow::updateFingerPanel ()
{
  QString f = m_hands->selectedFinger ();
  bool enrolled = m_enrolled.contains (f);
  bool idle = m_busy == Busy::None && m_device;

  m_fingerName->setText (f.isEmpty () ? tr ("No finger selected") : fingerLabel (f));
  m_fingerState->setText (f.isEmpty () ? QString ()
                          : enrolled ? tr ("Enrolled. Enrolling it again replaces the stored fingerprint.")
                                     : tr ("Not enrolled."));
  m_enrollButton->setText (enrolled ? tr ("Re-enroll this finger") : tr ("Enroll this finger"));
  m_enrollButton->setEnabled (idle && !f.isEmpty ());
  m_deleteButton->setEnabled (idle && enrolled);
  m_deleteAllButton->setEnabled (idle && !m_enrolled.isEmpty ());
  if (idle)
    m_testButton->setEnabled (!m_enrolled.isEmpty ());
}

void
MainWindow::setBusy (Busy busy)
{
  m_busy = busy;
  bool idle = busy == Busy::None;

  /* Only the tab of the running operation stays reachable while busy */
  for (int i = 0; i < m_tabs->count (); i++)
    m_tabs->setTabEnabled (i, idle ||
                           (busy == Busy::Enroll && i == ScanTab) ||
                           (busy == Busy::Verify && i == TestTab) ||
                           (busy == Busy::Delete && i == FingerTab));
  m_deviceCombo->setEnabled (idle);
  m_nextButton->setEnabled (idle && m_tabs->currentIndex () != TestTab);
  m_scanButton->setText (busy == Busy::Enroll ? tr ("Cancel") : tr ("Start enrollment"));
  m_scanButton->setEnabled (idle ? !m_hands->selectedFinger ().isEmpty () && m_device
                                 : busy == Busy::Enroll && !m_pending);
  m_testButton->setText (busy == Busy::Verify ? tr ("Stop") : tr ("Test"));
  m_testButton->setEnabled (idle ? false : busy == Busy::Verify && !m_pending);
  updateFingerPanel ();
}

void
MainWindow::setAnimationProgress (double fraction)
{
  /* Frames 1..38 of the original scan animation show a print filling in */
  const int first = 1, last = qMin (38, qMax (1, m_movie->frameCount () - 1));
  m_movie->jumpToFrame (first + qRound (qBound (0.0, fraction, 1.0) * (last - first)));
}

void
MainWindow::showError (const QString &message)
{
  QMessageBox::warning (this, tr ("Fprint GUI"), message);
}

void
MainWindow::setStatusIcon (QLabel *label, const QString &icon)
{
  if (icon.isEmpty ())
    label->clear ();
  else
    label->setPixmap (QPixmap (QString (":/res/%1.png").arg (icon)));
}

/*
 * ========================
 * Enrollment
 * ========================
 */

QString
MainWindow::nextHint ()
{
  static const char *hints[] = {
    QT_TR_NOOP ("the center of your fingertip"),
    QT_TR_NOOP ("the very tip of your finger"),
    QT_TR_NOOP ("the left edge of your fingertip"),
    QT_TR_NOOP ("the right edge of your fingertip"),
    QT_TR_NOOP ("the lower part, toward the first crease"),
    QT_TR_NOOP ("the upper left area"),
    QT_TR_NOOP ("the upper right area"),
    QT_TR_NOOP ("the lower left area"),
    QT_TR_NOOP ("the lower right area"),
    QT_TR_NOOP ("your finger slightly rotated"),
  };
  const int n = sizeof (hints) / sizeof (hints[0]);

  return tr ("Next touch: use %1.").arg (tr (hints[m_hintIndex++ % n]));
}

void
MainWindow::startEnroll ()
{
  QString finger = m_hands->selectedFinger ();

  if (!m_device || finger.isEmpty () || m_busy != Busy::None)
    return;

  if (m_enrolled.contains (finger) &&
      QMessageBox::question (this, tr ("Re-enroll finger"),
                             tr ("%1 is already enrolled. Enroll it again and replace the "
                                 "stored fingerprint?").arg (fingerLabel (finger))) != QMessageBox::Yes)
    {
      m_tabs->setCurrentIndex (FingerTab);
      return;
    }

  m_enrollFinger = finger;
  m_stagesDone = 0;
  m_retries = 0;
  m_hintIndex = 0;
  m_progress->setMaximum (qMax (1, m_device->enrollStages ()));
  m_progress->setValue (0);
  setAnimationProgress (0);
  m_scanTitle->setText (tr ("Enrolling: %1").arg (fingerLabel (finger)));
  m_scanStatus->setText (tr ("Waiting for the fingerprint reader. You may be asked for your password."));
  setStatusIcon (m_scanIcon, "fp-wait");
  m_scanHint->clear ();
  m_scanCounts->clear ();
  m_pending = true;
  setBusy (Busy::Enroll);

  m_device->run ({ { "Claim", { QString () } }, { "EnrollStart", { finger } } },
                 [this] (bool ok, const QString &error) {
    m_pending = false;
    m_scanButton->setEnabled (ok);
    if (!ok)
      {
        finishEnroll (false, error);
        return;
      }
    m_scanStatus->setText (tr ("Place your finger on the sensor. The first touch checks that "
                               "this finger is not already enrolled as another finger."));
    m_scanHint->setText (nextHint ());
  });
}

void
MainWindow::stopEnroll ()
{
  if (m_busy != Busy::Enroll || m_pending)
    return;
  m_pending = true;
  m_scanButton->setEnabled (false);
  m_device->run ({ { "EnrollStop", {} }, { "Release", {} } }, [this] (bool, const QString &) {
    finishEnroll (false, tr ("Enrollment cancelled."));
  });
}

void
MainWindow::onEnrollStatus (const QString &result, bool done)
{
  if (m_busy != Busy::Enroll || m_pending)
    return;

  if (result == "enroll-stage-passed")
    {
      m_stagesDone++;
      m_progress->setValue (m_stagesDone);
      setAnimationProgress (double (m_stagesDone) / m_progress->maximum ());
      setStatusIcon (m_scanIcon, "fp-ok");
      m_scanStatus->setText (tr ("Captured. Lift your finger."));
      m_scanHint->setText (nextHint ());
    }
  else if (result == "enroll-retry-scan")
    {
      m_retries++;
      setStatusIcon (m_scanIcon, "fp-error");
      m_scanStatus->setText (tr ("Not counted: this area is already captured or the image was unclear. "
                                 "Lift your finger and move to a different spot."));
      m_scanHint->setText (nextHint ());
    }
  else if (result == "enroll-swipe-too-short" || result == "enroll-finger-not-centered" ||
           result == "enroll-remove-and-retry")
    {
      m_retries++;
      setStatusIcon (m_scanIcon, "fp-error");
      m_scanStatus->setText (result == "enroll-finger-not-centered"
                             ? tr ("Center your finger on the sensor and try again.")
                             : tr ("Lift your finger completely and try again."));
    }

  if (m_retries || m_stagesDone)
    m_scanCounts->setText (tr ("Captured %1 · not counted %2").arg (m_stagesDone).arg (m_retries));

  if (!done)
    return;

  QString message;
  bool success = false;
  if (result == "enroll-completed")
    {
      success = true;
      message = tr ("%1 enrolled. You can now use it to log in and unlock the screen.")
                .arg (fingerLabel (m_enrollFinger));
    }
  else if (result == "enroll-duplicate")
    message = tr ("This finger is already enrolled as a different finger.");
  else if (result == "enroll-data-full")
    message = tr ("The fingerprint reader has no space left for more fingerprints.");
  else if (result == "enroll-disconnected")
    message = tr ("The fingerprint reader was disconnected.");
  else
    message = tr ("Enrollment failed (%1). Please try again.").arg (result);

  m_pending = true;
  m_scanButton->setEnabled (false);
  m_device->run ({ { "EnrollStop", {} }, { "Release", {} } },
                 [this, success, message] (bool, const QString &) {
    finishEnroll (success, message);
  });
}

void
MainWindow::finishEnroll (bool success, const QString &message)
{
  if (m_device && m_device->claimed ())
    m_device->stopAndRelease ();

  setStatusIcon (m_scanIcon, success ? "fp-ok" : "fp-error");
  m_scanStatus->setText (message);
  m_scanHint->setText (success ? tr ("Continue with the Test tab to try it.") : QString ());
  if (success)
    m_progress->setValue (m_progress->maximum ());
  setAnimationProgress (1.0);
  m_stagesDone = 0;
  m_pending = false;
  setBusy (Busy::None);
  refreshFingers ();
}

/*
 * ========================
 * Verification
 * ========================
 */

void
MainWindow::startVerify ()
{
  if (!m_device || m_busy != Busy::None)
    return;

  setStatusIcon (m_testIcon, "fp-wait");
  m_testStatus->setText (tr ("Touch the sensor with an enrolled finger."));
  m_pending = true;
  setBusy (Busy::Verify);
  m_device->run ({ { "Claim", { QString () } }, { "VerifyStart", { QString ("any") } } },
                 [this] (bool ok, const QString &error) {
    m_pending = false;
    m_testButton->setEnabled (ok);
    if (!ok)
      {
        if (m_device->claimed ())
          m_device->stopAndRelease ();
        setStatusIcon (m_testIcon, "fp-error");
        m_testStatus->setText (error);
        setBusy (Busy::None);
      }
  });
}

void
MainWindow::stopVerify ()
{
  if (m_busy != Busy::Verify || m_pending)
    return;
  m_pending = true;
  m_testButton->setEnabled (false);
  m_device->run ({ { "VerifyStop", {} }, { "Release", {} } }, [this] (bool, const QString &) {
    if (m_device->claimed ())
      m_device->stopAndRelease ();
    m_pending = false;
    setStatusIcon (m_testIcon, QString ());
    m_testStatus->setText (tr ("Test stopped."));
    setBusy (Busy::None);
  });
}

void
MainWindow::onVerifyStatus (const QString &result, bool done)
{
  if (m_busy != Busy::Verify || m_pending)
    return;

  const QString time = QTime::currentTime ().toString ("HH:mm:ss");
  QString text;
  bool match = result == "verify-match";

  if (match)
    text = tr ("Recognized");
  else if (result == "verify-no-match")
    text = tr ("Not recognized");
  else if (result == "verify-retry-scan" || result == "verify-swipe-too-short" ||
           result == "verify-finger-not-centered" || result == "verify-remove-and-retry")
    text = tr ("Unclear touch, try again");
  else if (result == "verify-disconnected")
    text = tr ("The fingerprint reader was disconnected");
  else
    text = tr ("Error (%1)").arg (result);

  if (done)
    {
      m_tests++;
      if (match)
        m_matches++;
    }

  setStatusIcon (m_testIcon, match ? "fp-ok" : done ? "fp-error" : "fp-wait");
  m_testStatus->setText (done ? tr ("%1 · %2 of %3 recognized").arg (text).arg (m_matches).arg (m_tests)
                              : text);
  auto *item = new QListWidgetItem (QIcon (QString (":/res/%1.png").arg (match ? "fp-ok" : "fp-error")),
                                    QString ("%1  %2").arg (time, text));
  m_testHistory->insertItem (0, item);

  if (!done)
    return;

  m_pending = true;
  m_testButton->setEnabled (false);
  m_device->run ({ { "VerifyStop", {} }, { "Release", {} } }, [this] (bool, const QString &) {
    if (m_device->claimed ())
      m_device->stopAndRelease ();
    m_pending = false;
    setBusy (Busy::None);
    m_testButton->setText (tr ("Test again"));
  });
}

/*
 * ========================
 * Deleting
 * ========================
 */

void
MainWindow::deleteFinger ()
{
  QString finger = m_hands->selectedFinger ();

  if (!m_device || !m_enrolled.contains (finger) ||
      QMessageBox::question (this, tr ("Delete fingerprint"),
                             tr ("Delete the stored fingerprint for %1?").arg (fingerLabel (finger)))
      != QMessageBox::Yes)
    return;

  setBusy (Busy::Delete);
  m_device->run ({ { "Claim", { QString () } }, { "DeleteEnrolledFinger", { finger } }, { "Release", {} } },
                 [this] (bool ok, const QString &error) {
    if (m_device->claimed ())
      m_device->stopAndRelease ();
    setBusy (Busy::None);
    if (!ok)
      showError (error);
    refreshFingers ();
  });
}

void
MainWindow::deleteAll ()
{
  if (!m_device || m_enrolled.isEmpty () ||
      QMessageBox::question (this, tr ("Delete all fingerprints"),
                             tr ("Delete all %n stored fingerprint(s)? Fingerprint login will stop "
                                 "working until you enroll again.", nullptr, m_enrolled.size ()))
      != QMessageBox::Yes)
    return;

  setBusy (Busy::Delete);
  m_device->run ({ { "Claim", { QString () } }, { "DeleteEnrolledFingers2", {} }, { "Release", {} } },
                 [this] (bool ok, const QString &error) {
    if (m_device->claimed ())
      m_device->stopAndRelease ();
    setBusy (Busy::None);
    if (!ok)
      showError (error);
    refreshFingers ();
  });
}

void
MainWindow::closeEvent (QCloseEvent *event)
{
  if (m_device)
    m_device->stopAndRelease ();
  event->accept ();
}
