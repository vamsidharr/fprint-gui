/*
 * SPDX-FileCopyrightText: 2026 fprint-gui contributors
 * SPDX-License-Identifier: GPL-3.0-or-later OR MPL-2.0
 *
 * Fprint GUI: two hands with a button on every finger. Enrolled fingers
 * are shown with green buttons.
 */
#pragma once

#include <QButtonGroup>
#include <QHash>
#include <QRadioButton>
#include <QWidget>

class HandPicker : public QWidget
{
  Q_OBJECT

public:
  explicit HandPicker (QWidget *parent = nullptr);

  QString selectedFinger () const;
  void selectFinger (const QString &finger);
  void setEnrolled (const QStringList &fingers);

signals:
  void fingerSelected (const QString &finger);

private:
  static QString styleFor (bool enrolled);

  QButtonGroup m_group;
  QHash<QString, QRadioButton *> m_buttons;
};
