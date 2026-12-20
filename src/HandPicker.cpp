/*
 * SPDX-FileCopyrightText: 2026 fprint-gui contributors
 * SPDX-License-Identifier: GPL-3.0-or-later OR MPL-2.0
 *
 * Fprint GUI: two hands with a button on every finger.
 */
#include "HandPicker.h"

#include "FprintdDevice.h"

#include <QLabel>
#include <QPixmap>

namespace {
struct FingerSpot
{
  const char *finger;
  int x, y;
};

/* Button positions over HandL.png / HandR.png, from the original FingerprintGUI.ui */
const FingerSpot SPOTS[] = {
  { "left-little-finger", 31, 38 },
  { "left-ring-finger", 45, 23 },
  { "left-middle-finger", 65, 16 },
  { "left-index-finger", 86, 25 },
  { "left-thumb", 117, 79 },
  { "right-thumb", 178, 79 },
  { "right-index-finger", 209, 23 },
  { "right-middle-finger", 229, 15 },
  { "right-ring-finger", 249, 20 },
  { "right-little-finger", 264, 36 },
};
}

HandPicker::HandPicker (QWidget *parent) : QWidget (parent)
{
  setFixedSize (320, 190);

  auto *left = new QLabel (this);
  left->setPixmap (QPixmap (":/res/HandL.png"));
  left->setGeometry (20, 6, 131, 154);
  auto *right = new QLabel (this);
  right->setPixmap (QPixmap (":/res/HandR.png"));
  right->setGeometry (175, 20, 131, 153);

  auto *leftText = new QLabel (tr ("Left hand"), this);
  leftText->setGeometry (20, 165, 120, 20);
  auto *rightText = new QLabel (tr ("Right hand"), this);
  rightText->setGeometry (195, 165, 120, 20);

  m_group.setExclusive (true);
  for (const FingerSpot &s : SPOTS)
    {
      auto *b = new QRadioButton (this);
      b->setGeometry (s.x, s.y, 14, 14);
      b->setToolTip (fingerLabel (s.finger));
      b->setStyleSheet (styleFor (false));
      b->setCursor (Qt::PointingHandCursor);
      m_group.addButton (b);
      m_buttons.insert (s.finger, b);
      const QString finger = s.finger;
      connect (b, &QRadioButton::toggled, this, [this, finger] (bool on) {
        if (on)
          emit fingerSelected (finger);
      });
    }
}

QString
HandPicker::styleFor (bool enrolled)
{
  const QString sfx = enrolled ? "_gn" : "";
  QString s;
  for (const char *state : { "unchecked", "checked" })
    {
      s += QString ("QRadioButton::indicator:%1 { image: url(:/res/radiobutton_%1%2.png); }\n")
           .arg (state, sfx);
      s += QString ("QRadioButton::indicator:%1:hover { image: url(:/res/radiobutton_%1_hover%2.png); }\n")
           .arg (state, sfx);
      s += QString ("QRadioButton::indicator:%1:pressed { image: url(:/res/radiobutton_%1_pressed%2.png); }\n")
           .arg (state, sfx);
    }
  return s;
}

QString
HandPicker::selectedFinger () const
{
  for (auto it = m_buttons.cbegin (); it != m_buttons.cend (); ++it)
    if (it.value ()->isChecked ())
      return it.key ();
  return QString ();
}

void
HandPicker::selectFinger (const QString &finger)
{
  if (QRadioButton *b = m_buttons.value (finger))
    b->setChecked (true);
}

void
HandPicker::setEnrolled (const QStringList &fingers)
{
  for (auto it = m_buttons.begin (); it != m_buttons.end (); ++it)
    {
      bool enrolled = fingers.contains (it.key ());
      it.value ()->setStyleSheet (styleFor (enrolled));
      it.value ()->setToolTip (fingerLabel (it.key ()) +
                               (enrolled ? tr (" (enrolled)") : QString ()));
    }
}
