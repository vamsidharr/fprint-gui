/*
 * SPDX-FileCopyrightText: 2026 fprint-gui contributors
 * SPDX-License-Identifier: GPL-3.0-or-later OR MPL-2.0
 *
 * Fprint GUI: client for one fprintd device (net.reactivated.Fprint).
 */
#include "FprintdDevice.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>

static const char *SERVICE = "net.reactivated.Fprint";
static const char *MANAGER_PATH = "/net/reactivated/Fprint/Manager";
static const char *MANAGER_IFACE = "net.reactivated.Fprint.Manager";
static const char *DEVICE_IFACE = "net.reactivated.Fprint.Device";
static const char *PROPS_IFACE = "org.freedesktop.DBus.Properties";

/* Enrolling may wait for a polkit password and many finger touches */
static const int CALL_TIMEOUT_MS = 5 * 60 * 1000;

QList<QDBusObjectPath>
FprintdDevice::listDevices (QString *error)
{
  QDBusMessage msg = QDBusMessage::createMethodCall (SERVICE, MANAGER_PATH,
                                                    MANAGER_IFACE, "GetDevices");
  QDBusReply<QList<QDBusObjectPath> > reply = QDBusConnection::systemBus ().call (msg);

  if (!reply.isValid ())
    {
      if (error)
        *error = fprintdErrorMessage (reply.error ().name (), reply.error ().message ());
      return {};
    }
  return reply.value ();
}

FprintdDevice::FprintdDevice (const QDBusObjectPath &path, QObject *parent)
  : QObject (parent), m_path (path.path ())
{
  QDBusConnection bus = QDBusConnection::systemBus ();

  bus.connect (SERVICE, m_path, DEVICE_IFACE, "EnrollStatus", this,
               SLOT (onEnrollStatus (QString, bool)));
  bus.connect (SERVICE, m_path, DEVICE_IFACE, "VerifyStatus", this,
               SLOT (onVerifyStatus (QString, bool)));
  bus.connect (SERVICE, m_path, DEVICE_IFACE, "VerifyFingerSelected", this,
               SLOT (onVerifyFingerSelected (QString)));
  bus.connect (SERVICE, m_path, PROPS_IFACE, "PropertiesChanged", this,
               SLOT (onPropertiesChanged (QString, QVariantMap, QStringList)));

  /*
   * A claim belongs to one fprintd process. If fprintd exits (it idle-exits,
   * and can crash or be restarted), any running operation is gone and no
   * further status signals will arrive.
   */
  auto *watcher = new QDBusServiceWatcher (SERVICE, bus,
                                           QDBusServiceWatcher::WatchForUnregistration, this);
  connect (watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
    m_dead = true;
    if (m_claimed)
      {
        m_claimed = false;
        emit serviceLost ();
      }
  });
}

QVariant
FprintdDevice::property (const char *name) const
{
  QDBusMessage msg = QDBusMessage::createMethodCall (SERVICE, m_path, PROPS_IFACE, "Get");

  msg << QString (DEVICE_IFACE) << QString (name);
  QDBusReply<QDBusVariant> reply = QDBusConnection::systemBus ().call (msg);
  return reply.isValid () ? reply.value ().variant () : QVariant ();
}

QString
FprintdDevice::name () const
{
  return property ("name").toString ();
}

QString
FprintdDevice::scanType () const
{
  return property ("scan-type").toString ();
}

int
FprintdDevice::enrollStages () const
{
  return property ("num-enroll-stages").toInt ();
}

QStringList
FprintdDevice::enrolledFingers (QString *error) const
{
  QDBusMessage msg = QDBusMessage::createMethodCall (SERVICE, m_path, DEVICE_IFACE,
                                                    "ListEnrolledFingers");

  msg << QString ();   /* empty = the calling user */
  QDBusReply<QStringList> reply = QDBusConnection::systemBus ().call (msg);

  if (!reply.isValid ())
    {
      if (reply.error ().name () != "net.reactivated.Fprint.Error.NoEnrolledPrints" && error)
        *error = fprintdErrorMessage (reply.error ().name (), reply.error ().message ());
      return {};
    }
  return reply.value ();
}

void
FprintdDevice::run (const QList<FprintdStep> &steps,
                    std::function<void(bool, QString)> done)
{
  m_dead = false;
  runStep (steps, std::move (done));
}

void
FprintdDevice::runStep (QList<FprintdStep> steps, std::function<void(bool, QString)> done)
{
  if (steps.isEmpty ())
    {
      done (true, QString ());
      return;
    }

  FprintdStep step = steps.takeFirst ();
  QDBusMessage msg = QDBusMessage::createMethodCall (SERVICE, m_path, DEVICE_IFACE, step.method);

  msg.setArguments (step.args);
  msg.setInteractiveAuthorizationAllowed (true);

  auto *watcher = new QDBusPendingCallWatcher (
    QDBusConnection::systemBus ().asyncCall (msg, CALL_TIMEOUT_MS), this);

  connect (watcher, &QDBusPendingCallWatcher::finished, this,
           [this, step, steps, done] (QDBusPendingCallWatcher *w) {
    w->deleteLater ();
    if (w->isError ())
      {
        QDBusError e = w->error ();
        /* Already claimed by us is fine; anything else aborts the sequence. */
        if (step.method == "Claim" && e.name () == "net.reactivated.Fprint.Error.AlreadyInUse" && m_claimed)
          {
            runStep (steps, done);
            return;
          }
        done (false, fprintdErrorMessage (e.name (), e.message ()));
        return;
      }
    if (step.method == "Claim" && !m_dead)
      m_claimed = true;
    else if (step.method == "Release")
      m_claimed = false;
    runStep (steps, done);
  });
}

void
FprintdDevice::stopAndRelease ()
{
  if (!m_claimed)
    return;

  QDBusConnection bus = QDBusConnection::systemBus ();
  for (const char *method : { "EnrollStop", "VerifyStop", "Release" })
    bus.call (QDBusMessage::createMethodCall (SERVICE, m_path, DEVICE_IFACE, method),
              QDBus::Block, 3000);
  m_claimed = false;
}

void
FprintdDevice::onEnrollStatus (const QString &result, bool done)
{
  emit enrollStatus (result, done);
}

void
FprintdDevice::onVerifyStatus (const QString &result, bool done)
{
  emit verifyStatus (result, done);
}

void
FprintdDevice::onVerifyFingerSelected (const QString &finger)
{
  emit verifyFingerSelected (finger);
}

void
FprintdDevice::onPropertiesChanged (const QString &iface, const QVariantMap &changed,
                                    const QStringList &)
{
  if (iface == DEVICE_IFACE && changed.contains ("finger-present"))
    emit fingerPresentChanged (changed.value ("finger-present").toBool ());
}

QString
fingerLabel (const QString &finger)
{
  static const QHash<QString, QString> labels = {
    { "left-thumb", QObject::tr ("Left thumb") },
    { "left-index-finger", QObject::tr ("Left index finger") },
    { "left-middle-finger", QObject::tr ("Left middle finger") },
    { "left-ring-finger", QObject::tr ("Left ring finger") },
    { "left-little-finger", QObject::tr ("Left little finger") },
    { "right-thumb", QObject::tr ("Right thumb") },
    { "right-index-finger", QObject::tr ("Right index finger") },
    { "right-middle-finger", QObject::tr ("Right middle finger") },
    { "right-ring-finger", QObject::tr ("Right ring finger") },
    { "right-little-finger", QObject::tr ("Right little finger") },
  };
  return labels.value (finger, finger);
}

QString
fprintdErrorMessage (const QString &name, const QString &message)
{
  if (name == "org.freedesktop.DBus.Error.ServiceUnknown")
    return QObject::tr ("The fingerprint service (fprintd) is not available.");
  if (name == "net.reactivated.Fprint.Error.PermissionDenied")
    return QObject::tr ("Permission denied. Authentication is required to manage fingerprints.");
  if (name == "net.reactivated.Fprint.Error.AlreadyInUse")
    return QObject::tr ("The fingerprint reader is in use by another program. Try again in a moment.");
  if (name == "net.reactivated.Fprint.Error.NoSuchDevice")
    return QObject::tr ("No fingerprint reader found.");
  if (name == "net.reactivated.Fprint.Error.NoEnrolledPrints")
    return QObject::tr ("No fingerprints are enrolled.");
  if (name == "org.freedesktop.DBus.Error.NoReply")
    return QObject::tr ("The fingerprint service did not respond in time.");
  return message.isEmpty () ? name : message;
}
