/*
 * SPDX-FileCopyrightText: 2026 fprint-gui contributors
 * SPDX-License-Identifier: GPL-3.0-or-later OR MPL-2.0
 *
 * Fprint GUI: enroll and test fingerprints through fprintd.
 */
#include "MainWindow.h"

#include <QApplication>
#include <QTabWidget>
#include <QTimer>

int
main (int argc, char *argv[])
{
  QApplication app (argc, argv);

  QApplication::setApplicationName ("fprint-gui");
  QApplication::setApplicationDisplayName ("Fprint GUI");
  QApplication::setApplicationVersion (FINGERPRINT_GUI_VERSION);
  QApplication::setDesktopFileName ("fprint-gui");

  MainWindow window;
  window.show ();

  /* Developer aid: render every tab to PNG files and exit. */
  const QString shots = qEnvironmentVariable ("FPRINT_GUI_SCREENSHOT_DIR");
  if (!shots.isEmpty ())
    QTimer::singleShot (300, &window, [&window, shots] {
      auto *tabs = window.findChild<QTabWidget *> ();
      for (int i = 0; tabs && i < tabs->count (); i++)
        {
          tabs->setCurrentIndex (i);
          QApplication::processEvents ();
          window.grab ().save (QString ("%1/tab%2.png").arg (shots).arg (i));
        }
      QApplication::quit ();
    });
  return app.exec ();
}
