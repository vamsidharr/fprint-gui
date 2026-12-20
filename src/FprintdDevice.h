/*
 * SPDX-FileCopyrightText: 2026 fprint-gui contributors
 * SPDX-License-Identifier: GPL-3.0-or-later OR MPL-2.0
 *
 * Fprint GUI: client for one fprintd device (net.reactivated.Fprint).
 */
#pragma once

#include <QDBusObjectPath>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <functional>

struct FprintdStep
{
  QString method;
  QVariantList args;
};

class FprintdDevice : public QObject
{
  Q_OBJECT

public:
  /* Paths of all devices fprintd knows about; error set on D-Bus failure. */
  static QList<QDBusObjectPath> listDevices (QString *error);

  explicit FprintdDevice (const QDBusObjectPath &path, QObject *parent = nullptr);

  QString path () const { return m_path; }
  QString name () const;
  QString scanType () const;
  int enrollStages () const;

  /* Fingers enrolled for the current user; empty if none. */
  QStringList enrolledFingers (QString *error = nullptr) const;

  /*
   * Run D-Bus methods on the device one after another (asynchronously,
   * allowing polkit to ask for a password). done(ok, errorMessage) is called
   * once, after the last step or the first failure.
   */
  void run (const QList<FprintdStep> &steps,
            std::function<void(bool ok, QString error)> done);

  /* Best-effort synchronous cleanup, e.g. when the window closes. */
  void stopAndRelease ();

  /* Whether this client currently holds the device claim */
  bool claimed () const { return m_claimed; }

signals:
  void enrollStatus (const QString &result, bool done);
  void verifyStatus (const QString &result, bool done);
  void verifyFingerSelected (const QString &finger);
  void fingerPresentChanged (bool present);
  /* fprintd went away (crashed, restarted or idle-exited) while we used it */
  void serviceLost ();

private slots:
  void onEnrollStatus (const QString &result, bool done);
  void onVerifyStatus (const QString &result, bool done);
  void onVerifyFingerSelected (const QString &finger);
  void onPropertiesChanged (const QString &iface, const QVariantMap &changed,
                            const QStringList &invalidated);

private:
  QVariant property (const char *name) const;
  void runStep (QList<FprintdStep> steps,
                std::function<void(bool, QString)> done);

  QString m_path;
  bool m_claimed = false;
  bool m_dead = false;
};

/* Human readable label for an fprintd finger name, e.g. "Right index finger" */
QString fingerLabel (const QString &finger);
/* Human readable message for an fprintd D-Bus error */
QString fprintdErrorMessage (const QString &name, const QString &message);
