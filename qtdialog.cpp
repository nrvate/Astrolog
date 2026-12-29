/*
** Astrolog (Version 8.00) File: qtdialog.cpp
**
** IMPORTANT NOTICE: Astrolog and all chart display routines and anything
** not enumerated below used in this program are Copyright (C) 1991-2026 by
** Walter D. Pullen (Astara@msn.com, http://www.astrolog.org/astrolog.htm).
** Permission is granted to freely use, modify, and distribute these
** routines provided these credits and notices remain unmodified with any
** altered or distributed versions of the program.
**
** More formally: This program is free software; you can redistribute it
** and/or modify it under the terms of the GNU General Public License as
** published by the Free Software Foundation; either version 2 of the
** License, or (at your option) any later version. This program is
** distributed in the hope that it will be useful and inspiring, but
** WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
** General Public License for more details, a copy of which is in the
** LICENSE.HTM file included with Astrolog, and at http://www.gnu.org
**
** This file implements the Qt Linux GUI backend's configuration dialogs,
** the initial curated subset of Windows' larger dialog set (wdialog.cpp):
** chart info entry, open/save chart, colors, object display, and object
** restriction. Each one edits the same global chart state the Windows
** dialogs of the same purpose do, and reuses the same platform independent
** validation/parsing/file I/O routines they call into (FValid*() in
** astrolog.h, NParseSz()/RParseSz() and FInputData()/FOutputData() in
** io.cpp), rather than reimplementing any of that logic here.
**
** Last code change made 8/24/2026.
*/

// The Qt headers this file needs. They may come before or after astrolog.h
// now that its feature macros are prefixed words (METAFILE, PSCRIPT,
// TIMEFUNC) that collide with nothing in Qt's own headers.
#include <QtWidgets/QDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QStyle>
#include <QtWidgets/QGroupBox>
#include <QtCore/QFile>
#include <QtGui/QPixmap>
#include <QtGui/QScreen>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QCompleter>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QListView>
// QFileSystemModel moved to QtGui in Qt6, like QAction; see the guard in
// qtdriver.cpp. Unguarded, this line failed every Qt6 build -- the nine
// Qt6 distributions of tools/build-check.sh and both Qt 6.8.3 release legs.
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QtGui/QFileSystemModel>
#else
#include <QtWidgets/QFileSystemModel>
#endif
#include <QtCore/QHash>
#include <QtCore/QTimer>
#include <QtCore/QEventLoop>
#include <functional>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QAbstractSpinBox>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QPlainTextEdit>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QListWidget>
#include <QtCore/QDir>
#include <QtCore/QDateTime>
#include <QtCore/QStringList>
#include <QtCore/QStringListModel>
#include <algorithm>
#include <QtCore/QEvent>
#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QVector>
#include <QtCore/QMimeData>
#include <QtGui/QClipboard>

#include "astrolog.h"
#include "qtdriver.h"
#include "ephproto.h"   // eph::kDefaultPort, the address field's default
#ifdef SWISS
#include "swephexp.h"   // swe_version(), swe_get_library_path() for About
#endif

// The git sha this build came from, shown in the About dialog's version
// line. Generated at build time by a FORCE rule in every makefile that
// compiles this file (and by tools/msvc-build-qt.cmd on the Windows
// runner), through tools/gitsha.py -- whose FORCE-plus-content-diff
// arrangement is why a new commit recompiles qtdialog.cpp and nothing
// else. gitsha.h itself is deliberately not tracked: its content would be
// the sha of the commit carrying it, which cannot be written before that
// commit exists. A build from a git archive -- tools/build-check.sh's
// containers, the release packaging's source export -- has no .git, the
// macro comes out empty, and the About line simply shows no bracket.
#if __has_include("gitsha.h")
#include "gitsha.h"
#endif
#ifndef szVersionGit
#define szVersionGit ""
#endif

#include <QtCore/QDir>
#include <QtCore/QDateTime>
#include <QtCore/QTemporaryFile>
#include <QtCore/QPointer>
#include <QtWidgets/QScrollBar>

#ifdef QT

// An editable combo showing "strCur" with "rgstr" as dropdown suggestions:
// the Qt counterpart of the SetEdit() + SetCombo() pairs Windows uses on
// most of its text fields. Order matters -- every addItem() has to precede
// setEditText(), because adding the first item resets the current index
// and would overwrite the edit text.

// Fill a combo the resource already placed, for the transcribed dialogs.
static void FillComboQt(QComboBox *pcb, CONST QString &strCur,
  CONST QStringList &rgstr)
{
  if (pcb == NULL)
    return;
  pcb->setEditable(fTrue);
  // Cleared first: "Now" and "Recall" fill the same boxes again, and each
  // press used to append the whole list of suggestions once more.
  pcb->clear();
  // addItem() before setEditText(): see the Progressions dialog.
  for (int i = 0; i < rgstr.size(); i++)
    pcb->addItem(rgstr[i]);
  pcb->setEditText(strCur);
}


// Daylight setting as the dialogs' combo fields display it: No, Yes,
// Autodetect, or the explicit offset. The ternary chain this replaces
// was carried by seven call sites.

static QString SzDstEditQt(real dst)
{
  return dst == 0.0 ? "No" : (dst == 1.0 ? "Yes" :
    (dst == dstAuto ? "Autodetect" : SzZone(dst)));
}


// A time zone as the dialogs' combo fields display it: SzZone()'s text
// without the leading '+' it puts on positive offsets, which the parse
// back reads fine but the list does not contain. Seven call sites
// carried this strip.

static QString SzZoneEditQt(real zon)
{
  char sz[cchSzMax];

  sprintf2(S(sz), "%s", SzZone(zon));
  return sz[0] == '+' ? &sz[1] : sz;
}


// A longitude or latitude as the dialogs' combo fields display it.
// SzLocation() pads the degrees to three columns so a chart header's two
// coordinates line up, and is.ichLocSplit counts those columns as fixed --
// so the pad on a sub-90 LATITUDE is the byte the split consumes and the
// latitude arrives trimmed, while the LONGITUDE keeps its own whenever it
// is under 100 degrees: " 97:44'35W" beside a "30:16'01N" that lines up
// with nothing. An edit field has nothing to line up with; trimmed for
// the fields, for the same reason StrTimEditQt() trims SzTim(). The parse
// back through RParseSz() reads leading spaces either way; Windows'
// SetEditSZOA() sets the padded text, so this is a small deliberate
// divergence from the oracle.

static QString SzCoordEditQt(CONST char *sz)
{
  while (*sz == ' ')
    sz++;
  return StrSzQt(sz);
}


// Copy a dialog field's text into a fixed char buffer, truncated to
// cchSzMax-1 characters plus the terminator. The one home for the
// truncating copy the dialog store sides hand-rolled over twenty of.

static void SzFieldQt(char *szDst, CONST QString &str)
{
  sprintf2(szDst, cchSzMax, "%.*s", cchSzMax-1,
    BaStrQt(str).constData());
}


// The name of an object number for display in a dialog field, or "None"
// for the -1 "no object" convention. Bounds-checked: settings arrive in
// this file from astrolog.as before any validator has run, and an
// unbounded index is undefined behaviour whether or not anything
// reaches it -- the same rule the deca and city combos below the
// Graphics dialog follow (see the comment at their guard).

static CONST char *SzObjNameQt(int obj)
{
  return FBetween(obj, 0, cObj) ? szObjName[obj] : "None";
}

// The suggestion lists Windows puts on the chart info fields, from
// SetEditMDYT() and SetEditSZOA() in wdialog.cpp. Kept identical to
// Windows including the year range, which upstream hardcodes.

static QStringList RgstrMonthQt()
{
  QStringList rgstr;
  int i;

  for (i = 1; i <= cSign; i++)
    rgstr.append(szMonth[i]);
  return rgstr;
}

static QStringList RgstrDayQt()
{
  QStringList rgstr;
  int i;

  for (i = 0; i <= 25; i += 5)
    rgstr.append(QString::number(Max(i, 1)));
  return rgstr;
}

static QStringList RgstrYearQt()
{
  QStringList rgstr;
  int i;

  for (i = 2020; i <= 2030; i++)
    rgstr.append(QString::number(i));
  return rgstr;
}

// SzTim() pads the hour to two columns so a text chart's rows line up
// under each other. An edit field has nothing to line up with, so there
// the padding reads as an indent: 8:15am showed as " 8:15am", beside a
// dropdown whose own entries are unpadded. Trimmed for the fields only --
// the text charts, and the summary lines that imitate them, still pad.

static QString StrTimEditQt(real tim)
{
  return QString::fromLatin1(SzTim(tim)).trimmed();
}

static QStringList RgstrTimeQt()
{
  QStringList rgstr;

  rgstr.append("Midnight");
  rgstr.append(us.fEuroTime ? "6:00" : "6:00am");
  rgstr.append("Noon");
  rgstr.append(us.fEuroTime ? "18:00" : "6:00pm");
  return rgstr;
}

// Windows' SetEditSZOA() offers only No/Yes here, and its individual
// dialogs append "Autodetect" where they want it. This port shows
// Autodetect in every chart info dialog rather than resolving it away
// (see ShowChartInfoForQt), so it belongs in every list -- a value you
// can see but not pick would be worse than the small divergence.
static QStringList RgstrDstQt()
{
  QStringList rgstr;

  rgstr.append("No");
  rgstr.append("Yes");
  rgstr.append("Autodetect");
  return rgstr;
}

// Every three letter zone abbreviation that isn't a daylight or war time
// variant, shown as "<offset> <abbreviation>" -- except LMT and LAT,
// which have no fixed offset to print.
static QStringList RgstrZoneQt()
{
  QStringList rgstr;
  char sz[cchSzDef];
  int i;

  for (i = 0; i < cZone; i++) {
    if (szZon[i][1] && szZon[i][1] != 'D' && szZon[i][1] != 'W' &&
      szZon[i][2] && szZon[i][2] != 'D') {
      if (rZon[i] != zonLMT && rZon[i] != zonLAT)
        sprintf2(S(sz), "%s %s", SzZone(rZon[i]), szZon[i]);
      else
        sprintf2(S(sz), "%s", SzZone(rZon[i]));
      rgstr.append(sz);
    }
  }
  return rgstr;
}

static QStringList RgstrLonQt()
{
  QStringList rgstr;

  rgstr.append("122W20");
  rgstr.append("0E00");
  return rgstr;
}

static QStringList RgstrLatQt()
{
  QStringList rgstr;

  rgstr.append("47N36");
  rgstr.append("0S00");
  return rgstr;
}


// Qt delivers wheel events to whatever widget sits under the pointer, so
// scrolling one of the tall settings dialogs silently changes any combo
// box that slides past the cursor -- Wheel Fill, Character Scale, a color
// picker. Windows' dialogs are fixed size with nothing to scroll, so the
// hazard is specific to this port. Swallow the wheel on any combo that
// isn't focused and hand it to the enclosing scroll area instead, so the
// dialog scrolls and the value stays put. Clicking a combo still focuses
// it, after which the wheel adjusts it as usual.

static void TameEditComboQt(QComboBox *pcb);

// The row the user SELECTED in a list, or -1, which is what Windows'
// LB_GETCURSEL answers. Not currentRow(): a list reached with Tab makes
// its first row "current" without selecting or highlighting it, and
// everything that asked for the current row then acted on a row nobody
// had picked -- OK in the chart list loaded chart 0, Delete Chart deleted
// it, Apply Info took the atlas's first city over the typed location.
static int NListSelRowQt(QListWidget *plist)
{
  QListWidgetItem *pitem = plist != NULL ? plist->currentItem() : NULL;

  return pitem != NULL && pitem->isSelected() ? plist->currentRow() : -1;
}


class NoComboWheelQt : public QObject
{
public:
  bool eventFilter(QObject *pobj, QEvent *pev) override
  {
    QWidget *pw;

    // Anything about to step through the list or open it starts from the
    // text the box shows NOW. TameEditComboQt() lines the two up when the
    // dialog opens, and every setEditText() after that -- a "Now" button,
    // an atlas lookup, the user's typing -- leaves the index behind
    // again: Transits open on "Mar", Now to "Oct", Down gave "Apr".
    if (pev->type() == QEvent::MouseButtonPress ||
      pev->type() == QEvent::Wheel || (pev->type() == QEvent::KeyPress &&
      (((QKeyEvent *)pev)->key() == Qt::Key_Up ||
      ((QKeyEvent *)pev)->key() == Qt::Key_Down ||
      ((QKeyEvent *)pev)->key() == Qt::Key_PageUp ||
      ((QKeyEvent *)pev)->key() == Qt::Key_PageDown ||
      ((QKeyEvent *)pev)->key() == Qt::Key_F4)))
      TameEditComboQt(qobject_cast<QComboBox *>(pobj));
    if (pev->type() != QEvent::Wheel)
      return QObject::eventFilter(pobj, pev);
    pw = qobject_cast<QWidget *>(pobj);
    if (pw == NULL || pw->hasFocus())
      return QObject::eventFilter(pobj, pev);
    for (QWidget *ppar = pw->parentWidget(); ppar != NULL;
      ppar = ppar->parentWidget()) {
      QScrollArea *psa = qobject_cast<QScrollArea *>(ppar);
      if (psa != NULL) {
        QCoreApplication::sendEvent(psa->viewport(), pev);
        break;
      }
    }
    return fTrue;
  }
};

// Apply the above to every combo in a dialog. Call just before exec().
// Astrolog's planet icon, the astrlog3.ico that every Windows dialog
// shows. Looked for next to the binary, in the data directory and in the
// working directory, the same three places the bundled fonts are.
static QPixmap PixAstrologIconQt()
{
  static QPixmap pix;
  static flag fTried = fFalse;

  if (!fTried) {
    fTried = fTrue;
    QStringList rgstr;
    rgstr << QCoreApplication::applicationDirPath() + "/astrlog3.ico"
          << StrDataDirQt() + "/astrlog3.ico"
          << QDir::currentPath() + "/astrlog3.ico";
    for (int i = 0; i < rgstr.size(); i++)
      if (QFile::exists(rgstr[i])) {
        pix = QPixmap(rgstr[i]);
        if (!pix.isNull() && pix.height() > 24)
          pix = pix.scaledToHeight(24, Qt::SmoothTransformation);
        break;
      }
  }
  return pix;
}

// The mnemonic letter of a label, or a null character if it has none.
// "&&" is a literal ampersand, not a marker, so it is skipped.

static QChar ChMnemonicQt(CONST QString &str)
{
  for (int i = 0; i < str.size() - 1; i++) {
    if (str[i] != QChar('&'))
      continue;
    if (str[i+1] == QChar('&')) {
      i++;
      continue;
    }
    return str[i+1].toLower();
  }
  return QChar();
}


// Windows dialogs activate a control from its mnemonic letter alone --
// "s" ticks "&Sun" -- while Qt wants Alt held. Both take the mnemonics
// from the same "&" in astrolog.rc; only the routing differs.
//
// Installed on the dialog rather than on each control, so it sees the key
// after the focused widget has declined it. A field that takes typing
// therefore keeps its letters -- otherwise typing a chart name into Set
// Chart Info would tick boxes across the dialog.
//
// Duplicated mnemonics cycle, the way Windows cycles rather than always
// firing the first: dlgRestrict alone has several letters used twice.

// Does this control want the raw keystroke for itself? A text field takes
// letters, and a combo or list takes the arrow keys, so neither can have
// them stolen for navigation.

static flag FWidgetTakesKeysQt(QWidget *pw, flag fArrow)
{
  if (qobject_cast<QLineEdit *>(pw) != NULL ||
    qobject_cast<QAbstractSpinBox *>(pw) != NULL ||
    qobject_cast<QTextEdit *>(pw) != NULL ||
    qobject_cast<QPlainTextEdit *>(pw) != NULL)
    return fTrue;
  QComboBox *pcb = qobject_cast<QComboBox *>(pw);
  if (pcb != NULL)
    return fArrow || pcb->isEditable();
  return fArrow && qobject_cast<QAbstractItemView *>(pw) != NULL;
}


// The focusable control nearest to pwFrom in the given direction, by where
// the controls actually sit rather than by the order they were built in.
//
// Qt moves focus on an arrow key by walking the tab chain, so in Object
// Restrictions -- where the resource lists OK and Cancel before all 52
// checkboxes -- pressing Up on the OK button, which is where focus starts,
// wrapped to the end of the chain and landed on "Recall" at the far side
// of the dialog. Cancel is sitting directly above OK. Windows' dialogs
// walk their tab order too, so this is a divergence, and a deliberate one:
// the layout is a 2D grid of columns and the arrows should follow it.
//
// Scored so the control most nearly straight ahead wins: distance along
// the direction pressed, plus a heavy penalty for drifting sideways.

static QWidget *PwArrowTargetQt(QDialog *pdlg, QWidget *pwFrom, int key)
{
  QWidget *pwBest = NULL;
  long lBest = 0;

  if (pwFrom == NULL)
    return NULL;
  QPoint ptFrom = pwFrom->mapTo(pdlg, pwFrom->rect().center());
  for (QWidget *pw : pdlg->findChildren<QWidget *>()) {
    if (pw == pwFrom || pw->focusPolicy() == Qt::NoFocus ||
      !pw->isEnabled() || !pw->isVisibleTo(pdlg))
      continue;
    QPoint pt = pw->mapTo(pdlg, pw->rect().center());
    int dx = pt.x() - ptFrom.x(), dy = pt.y() - ptFrom.y();
    int nAhead, nSide;
    switch (key) {
    case Qt::Key_Up:    nAhead = -dy; nSide = dx; break;
    case Qt::Key_Down:  nAhead =  dy; nSide = dx; break;
    case Qt::Key_Left:  nAhead = -dx; nSide = dy; break;
    default:            nAhead =  dx; nSide = dy; break;
    }
    if (nAhead <= 0)
      continue;
    long l = (long)nAhead + 4L*(long)NAbs(nSide);
    if (pwBest == NULL || l < lBest) {
      pwBest = pw;
      lBest = l;
    }
  }
  return pwBest;
}


// Keyboard behaviour every dialog built from the resource shares: bare
// mnemonic letters, and arrow keys that follow the layout.

class MnemonicKeysQt : public QObject
{
public:
  bool eventFilter(QObject *pobj, QEvent *pev) override
  {
    QDialog *pdlg;
    QWidget *pwFocus;
    QChar ch;

    if (pev->type() != QEvent::KeyPress)
      return QObject::eventFilter(pobj, pev);
    QKeyEvent *pke = (QKeyEvent *)pev;
    if ((pke->modifiers() & ~Qt::KeypadModifier) != Qt::NoModifier)
      return QObject::eventFilter(pobj, pev);
    int key = pke->key();
    flag fArrow = key == Qt::Key_Up || key == Qt::Key_Down ||
      key == Qt::Key_Left || key == Qt::Key_Right;
    pdlg = qobject_cast<QDialog *>(pobj);
    // On a button rather than on the dialog, for the arrows alone. A
    // filter on the dialog only sees a key its focused child ignored, and
    // a button does not ignore an arrow: it takes it and walks the tab
    // chain itself. So the arrow branch below was never reached from a
    // keyboard, only from a test that sent the key to the dialog.
    if (pdlg == NULL) {
      QWidget *pwBtn = qobject_cast<QWidget *>(pobj);
      if (!fArrow || pwBtn == NULL)
        return QObject::eventFilter(pobj, pev);
      pdlg = qobject_cast<QDialog *>(pwBtn->window());
    }
    if (pdlg == NULL)
      return QObject::eventFilter(pobj, pev);
    pwFocus = pdlg->focusWidget();

    if (fArrow) {
      if (FWidgetTakesKeysQt(pwFocus, fTrue))
        return QObject::eventFilter(pobj, pev);
      // A radio button only lets an arrow through when its group has
      // nothing further that way. Windows wraps to the other end of the
      // group there and selects it; leaving the group for whatever
      // control lay nearest is what this did.
      QRadioButton *prb = qobject_cast<QRadioButton *>(pwFocus);
      if (prb != NULL && prb->group() != NULL) {
        QList<QAbstractButton *> rgpbGroup = prb->group()->buttons();
        if (rgpbGroup.size() > 1) {
          QAbstractButton *pbTo = key == Qt::Key_Down ||
            key == Qt::Key_Right ? rgpbGroup.first() : rgpbGroup.last();
          if (pbTo == prb)
            return true;
          pbTo->setFocus(Qt::TabFocusReason);
          pbTo->click();
          return true;
        }
      }
      QWidget *pwTo = PwArrowTargetQt(pdlg, pwFocus, key);
      if (pwTo == NULL)
        return QObject::eventFilter(pobj, pev);
      pwTo->setFocus(Qt::TabFocusReason);
      return true;
    }

    QString str = pke->text().toLower();
    if (str.size() != 1 || !str[0].isLetterOrNumber())
      return QObject::eventFilter(pobj, pev);
    // Anything that accepts typed text keeps the keystroke.
    if (FWidgetTakesKeysQt(pwFocus, fFalse))
      return QObject::eventFilter(pobj, pev);

    // findChildren() walks in creation order, which is the order the
    // resource lists the controls in, which is the tab order.
    QList<QAbstractButton *> rgpb;
    for (QAbstractButton *pb : pdlg->findChildren<QAbstractButton *>()) {
      if (!pb->isEnabled() || !pb->isVisibleTo(pdlg))
        continue;
      ch = ChMnemonicQt(pb->text());
      if (!ch.isNull() && ch == str[0])
        rgpb.append(pb);
    }
    // A label's mnemonic moves to the control it labels, as a Windows
    // static text's moves to the next control: "&Ephemeris:" to the list
    // under it. Only when no button has the letter, so every button keeps
    // the letter it had before labels were asked.
    if (rgpb.isEmpty()) {
      for (QLabel *pl : pdlg->findChildren<QLabel *>()) {
        QWidget *pwBuddy = pl->buddy();
        if (pwBuddy == NULL || !pl->isVisibleTo(pdlg) ||
          !pwBuddy->isEnabled() || !pwBuddy->isVisibleTo(pdlg))
          continue;
        ch = ChMnemonicQt(pl->text());
        if (!ch.isNull() && ch == str[0]) {
          pwBuddy->setFocus(Qt::ShortcutFocusReason);
          return true;
        }
      }
      return QObject::eventFilter(pobj, pev);
    }
    // A mnemonic only one control carries presses it. An AMBIGUOUS one --
    // several share the letter -- only moves the focus to the next match,
    // and the user presses Space or Enter to act: that is what Windows'
    // dialog manager is documented to do (not measured here: nothing a
    // scenario can see tells a focused button from a pressed one in the
    // one dialog that has such a pair), and it is what keeps a bare "a"
    // in the chart
    // list, meant for the L&atitude sort, from pressing "Delete &All",
    // which asks nothing. This used to focus AND click, on the strength
    // of a check against the Transits dialog's "&Now" and "N&one" -- a
    // pair that is not ambiguous at all, the radio's letter being o. A
    // radio button is still selected by the focus reaching it, as a
    // Windows auto radio button is.
    int i = rgpb.indexOf(qobject_cast<QAbstractButton *>(pwFocus));
    QAbstractButton *pb = rgpb[(i + 1) % rgpb.size()];
    pb->setFocus(Qt::ShortcutFocusReason);
    if (rgpb.size() == 1 || qobject_cast<QRadioButton *>(pb) != NULL)
      pb->click();
    return true;
  }
};


// Make an editable combo behave as Windows' CBS_DROPDOWN does: a text
// field with a list of suggestions beside it, and nothing that rewrites
// the text on its own. Three Qt defaults each break that.
//
// The completer is the one that bit. setEditable() installs an inline
// one, and QLineEdit accepts the completer's current completion on Enter
// whenever the text is selected through to its end -- which is the state
// every box is in after a Tab into it. The completer has been given no
// prefix at that point, so its "current completion" is simply the first
// row of the list: Tab into any Object Selections body, press Enter, and
// the box reads "Vulcan" with the key swallowed, so the dialog stays open
// looking as if nothing happened. The next OK then renames the slot.
//
// The insert policy appends whatever Enter was pressed on to the list as
// a new entry. And the current index stays at zero under setEditText(),
// so the list opens with its first row highlighted and the arrow keys
// step from there rather than from what the box shows.

static void TameEditComboQt(QComboBox *pcb)
{
  if (pcb == NULL || !pcb->isEditable())
    return;
  pcb->setCompleter(NULL);
  pcb->setInsertPolicy(QComboBox::NoInsert);
  QString str = pcb->currentText();
  int i = pcb->findText(str);
  if (i != pcb->currentIndex()) {
    // Index -1 clears the text; nothing listening should see that blink.
    QSignalBlocker blockCombo(pcb), blockEdit(pcb->lineEdit());
    pcb->setCurrentIndex(i);
    pcb->setEditText(str);
  }
}


// Defined in qtdriver.cpp beside the palette it belongs with.
extern void ApplyTitleBarThemeQt(QWidget *pw);

static void PrepareDialogQt(QDialog *pdlg)
{
  static NoComboWheelQt filter;

  // The title bar is not ours to paint on Windows unless we ask, and a
  // dark dialog under a white header was the last light thing left.
  ApplyTitleBarThemeQt(pdlg);

  for (QComboBox *pcb : pdlg->findChildren<QComboBox *>()) {
    pcb->setFocusPolicy(Qt::StrongFocus);
    pcb->installEventFilter(&filter);
    TameEditComboQt(pcb);
  }

  // Show the *start* of every field's text. Qt leaves a QLineEdit's cursor
  // at the end of text set programmatically, so a value too long for its
  // box is scrolled to show its tail: the septile's 51.428571 degrees came
  // up reading "8571", which looks like a corrupt number rather than a
  // field that needs widening. Windows' edit controls show the head.
  for (QLineEdit *pe : pdlg->findChildren<QLineEdit *>())
    pe->setCursorPosition(0);

  // Size the dialog to what it holds. Every Windows dialog is a fixed size
  // that fits its contents exactly; a Qt dialog left at whatever size it
  // was given crops its content behind a scrollbar instead. Any dialog
  // still using a scroll area is asked for the size of the widget inside
  // it, capped so a very long list can't grow taller than a screen.
  for (QScrollArea *psa : pdlg->findChildren<QScrollArea *>()) {
    QWidget *pw = psa->widget();
    if (pw == NULL)
      continue;
    QSize siz = pw->sizeHint();
    psa->setMinimumSize(QSize(Min(siz.width() + 32, 1500),
      Min(siz.height() + 8, 900)));
  }
  // Windows shows its planet icon (astrlog3.ico, the "icon3" resource) in
  // every one of these dialogs, and in nearly all of them it sits just to
  // the left of the Cancel button -- dlgAspect has it at x 235 with Cancel
  // at 320, dlgObject at 200 with Cancel at 280, and so on. Rather than
  // place it by hand in twenty-odd dialogs, find each button box and slot
  // the icon in ahead of it.
  QPixmap pixIcon = PixAstrologIconQt();
  if (!pixIcon.isNull())
    for (QDialogButtonBox *pbb : pdlg->findChildren<QDialogButtonBox *>()) {
      QBoxLayout *pblOwner = NULL;
      int iItem = -1;

      // Find the box layout holding this button box, and where in it.
      QList<QBoxLayout *> rgpbl = pdlg->findChildren<QBoxLayout *>();
      QBoxLayout *pblTop = qobject_cast<QBoxLayout *>(pdlg->layout());
      if (pblTop != NULL)
        rgpbl.prepend(pblTop);
      for (QBoxLayout *pbl : rgpbl) {
        for (int i = 0; i < pbl->count(); i++)
          if (pbl->itemAt(i)->widget() == pbb) {
            pblOwner = pbl; iItem = i; break;
          }
        if (pblOwner != NULL)
          break;
      }
      if (pblOwner == NULL)
        continue;
      QLabel *plIcon = new QLabel();
      plIcon->setPixmap(pixIcon);
      if (pblOwner->direction() == QBoxLayout::LeftToRight ||
        pblOwner->direction() == QBoxLayout::RightToLeft)
        pblOwner->insertWidget(iItem, plIcon);
      else {
        // A vertical layout: put the icon and the buttons on one row, so
        // the icon ends up beside Cancel rather than above it.
        pblOwner->removeWidget(pbb);
        QHBoxLayout *prow = new QHBoxLayout();
        prow->addStretch(1);
        prow->addWidget(plIcon);
        prow->addSpacing(8);
        prow->addWidget(pbb);
        pblOwner->insertLayout(iItem, prow);
      }
    }

  pdlg->adjustSize();
}


// Put initial focus where Windows puts it. Seven of its dialogs call
// SetFocus() from WM_INITDIALOG (the list is in wdialog.cpp: DlgCommand,
// DlgInfo, DlgDefault, DlgTransit, DlgProgress, DlgList, DlgGraphics)
// rather than let the dialog manager leave it on the first tab stop,
// which in every one of them is the OK button. Qt's default is the same
// as Win32's, so it needs the same override -- without it the Enter
// Command Line box opens with OK focused and you have to Tab into the
// field before typing, where on Windows you just type.
//
// Note Windows does not select the existing text when it does this (its
// handlers return fFalse, so no EM_SETSEL follows), and neither does
// this: the caret lands at the head of the field, which is where
// PrepareDialogQt() has already put it.
static void FocusDialogQt(QWidget *pw)
{
  if (pw != NULL)
    pw->setFocus();
}


// Format a real the way Windows' SetEditR() does, so the orb and
// influence grids show the same number of decimals Windows does rather
// than QString::number()'s full precision.
static QString SzFormatRQt(real r, int n)
{
  char sz[cchSzDef];

  FormatR(S(sz), r, n);
  return QString(sz);
}


// And the other direction. Windows reads every numeric dialog field
// through GetEditN()/GetEditR() (wdialog.cpp:194 and 205), which are
// NFromSz() and RFromSz() -- Astrolog's own parsers, and they accept more
// than a plain decimal. A leading "#" makes an integer hexadecimal and
// "##" makes it binary, and EITHER kind may be an AstroExpression when it
// starts with "~", evaluated on the spot.
//
// QString::toInt() and toDouble() accept none of that and answer 0, so
// every one of those spellings worked on Windows and silently became zero
// here -- in about forty fields, which is every number this port's
// dialogs read.

static int NFieldQt(CONST QString &str)
{
  QByteArray ba = BaStrQt(str);

  return NFromSz(ba.constData());
}


static real RFieldQt(CONST QString &str)
{
  QByteArray ba = BaStrQt(str);

  return RFromSz(ba.constData());
}


/*
******************************************************************************
** Dialogs transcribed from astrolog.rc.
******************************************************************************
*/

// Windows measures dialogs in "dialog units": one horizontal unit is a
// quarter of the dialog font's average character width, one vertical unit
// an eighth of its line height. Placing controls at the resource's own
// coordinates through that conversion reproduces the original layout
// exactly, and scales with whatever font the desktop is set to.
//
// This exists because rebuilding these dialogs out of nested Qt layouts
// does not. Inferring "two columns here, a group box there" from the
// resource gets the structure right but not the density: every layout
// level contributes its own margins and spacing, and the result came out
// close to twice as tall and wide as the original. Transcribing the
// numbers avoids the guesswork entirely.

enum {
  ctlCheck, ctlLabel, ctlGroup, ctlButton, ctlIcon, ctlEdit, ctlCombo,
  ctlRadio, ctlList
};

// Each control carries the symbol the resource gave it, split into a
// prefix and any trailing number: "deo07" arrives as szId "deo", nIdx 7.
// A dialog then asks for what it needs by name -- PwRcFindQt("IDOK") -- or
// by prefix and index -- PwRcFindIdxQt("deo", 7).
// How many font choices dlgGraphics offers (text, signs, houses, objects,
// aspects, nakshatras).
#define cFontEntry 6

typedef struct {
  int nType;
  CONST char *szText;
  CONST char *szId;
  int nIdx;
  int x, y, dx, dy;   // In dialog units, as the resource gives them.
} RCCTL;

#include "qtrcdlg.h"

// One built control, so a caller can find what it needs to wire up.
typedef struct {
  CONST RCCTL *pctl;
  QWidget *pw;
} RCBUILT;

// Find a built control by the symbol the resource gave it -- the whole
// symbol, carrying no index.
//
// rc2qt.py splits a trailing run of digits off a symbol into nIdx, so
// "dbRe_R0" arrives as szId "dbRe_R" with nIdx 0, and only a symbol
// ending in no digits gets nIdx -1. Matching szId alone would return
// whichever of "dbRe_R0", "dbRe_R1" and "dbRe_R" the table listed first.
// Callers wanting an indexed control use PwRcFindIdxQt().
static QWidget *PwRcFindQt(CONST QVector<RCBUILT> &rgbuilt, CONST char *szId)
{
  for (int i = 0; i < rgbuilt.size(); i++)
    if (rgbuilt[i].pw != NULL && rgbuilt[i].pctl->nIdx < 0 &&
      strcmp(rgbuilt[i].pctl->szId, szId) == 0)
      return rgbuilt[i].pw;
  return NULL;
}

// Wire the OK and Cancel a transcribed dialog got from its resource.
static void RcWireOkCancelQt(QDialog *pdlg, CONST QVector<RCBUILT> &rgbuilt);

// Same, for the numbered runs of controls: PwRcFindIdxQt(rg, "deo", 7).
static QWidget *PwRcFindIdxQt(CONST QVector<RCBUILT> &rgbuilt,
  CONST char *szId, int nIdx)
{
  for (int i = 0; i < rgbuilt.size(); i++)
    if (rgbuilt[i].pw != NULL && rgbuilt[i].pctl->nIdx == nIdx &&
      strcmp(rgbuilt[i].pctl->szId, szId) == 0)
      return rgbuilt[i].pw;
  return NULL;
}


static CONST RCCTL *PctlBuiltQt(CONST QVector<RCBUILT> *prg, int i)
{
  return (*prg)[i].pctl;
}


// Shrink one control's own font until its text fits the box the resource
// gave it. Only the text changes size; the box stays where it is, so the
// dialog keeps Windows' proportions.
// How much wider than its box a control's text is, as a ratio. 1.0 or
// less means it fits.
//
// Shrinking the offending control's font instead would fit, but leaves a
// dialog a patchwork of type sizes. The resource's boxes are in dialog
// units derived from the dialog font, so the fix is to widen the unit
// for the whole dialog and let it grow: one type size, layout unchanged.
static real RRcTextRatioQt(QWidget *pw, CONST QString &str, int dxBox)
{
  if (str.isEmpty() || dxBox <= 0)
    return 1.0;
  QFontMetrics fm(pw->font());
  int dxText = fm.horizontalAdvance(str) + 6;

  return dxText <= dxBox ? 1.0 : (real)dxText / (real)dxBox;
}


// Lay a transcribed dialog out. Widgets are positioned absolutely rather
// than through a layout, which is the whole point -- the resource has
// already decided where everything goes.
static void RcBuildDialogQt(QDialog *pdlg, CONST RCCTL *rgctl, int cctl,
  int dxDlg, int dyDlg, QVector<RCBUILT> *prgbuilt)
{
  // Windows' own units: one horizontal unit is a quarter of the dialog
  // font's average character width, one vertical an eighth of its line
  // height. Keeping them exactly that keeps the resource's proportions.
  //
  // Two alternatives are wrong. Widening the units so the longest label
  // fits nearly doubles the dialog. Shrinking the dialog font does
  // nothing, since the base unit derives from that same font, so the
  // space shrinks as fast as the text in it.
  QFontMetrics fm(pdlg->font());
  int dxBase = fm.averageCharWidth(), dyBase = fm.height();
  int i, iPass;
  QLabel *plPend = NULL;

  // Every dialog built from the resource answers bare mnemonic letters,
  // which is where Windows' dialogs act on them. Installed here rather
  // than in PrepareDialogQt() because the restriction dialogs never call
  // that, and they are the ones with 52 checkboxes to reach.
  static MnemonicKeysQt filterMnemonic;
  pdlg->installEventFilter(&filterMnemonic);

  prgbuilt->clear();
  prgbuilt->resize(cctl);

  // Group boxes first: they are frames the other controls sit inside, and
  // sibling widgets paint in creation order, so building them later would
  // draw the frames over their own contents.
  for (iPass = 0; iPass < 2; iPass++)
    for (i = 0; i < cctl; i++) {
      CONST RCCTL *pctl = &rgctl[i];
      if ((pctl->nType == ctlGroup) != (iPass == 0))
        continue;
      QString str = QString(pctl->szText);
      QWidget *pw = NULL;

      switch (pctl->nType) {
      case ctlGroup:
        pw = new QGroupBox(str, pdlg);
        break;
      case ctlCheck:
        pw = new QCheckBox(str, pdlg);
        break;
      case ctlRadio:
        // Left ungrouped on purpose: Qt would otherwise make every radio
        // in the dialog mutually exclusive, where the resource has
        // several independent groups. Each dialog groups its own.
        pw = new QRadioButton(str, pdlg);
        ((QRadioButton *)pw)->setAutoExclusive(fFalse);
        break;
      case ctlLabel: {
        // A static label's "&" is the shortcut to the control after it,
        // as on Windows; Qt wants that control named as the buddy, which
        // happens below when it is built. Wrapping matches Windows,
        // whose static text wraps inside its rectangle.
        QLabel *pl = new QLabel(str, pdlg);
        if (str.contains(QChar('&')))
          plPend = pl;
        pl->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        pw = pl;
        break; }
      case ctlButton:
        pw = new QPushButton(str, pdlg);
        break;
      case ctlEdit:
        pw = new QLineEdit(pdlg);
        break;
      case ctlCombo:
        pw = new QComboBox(pdlg);
        break;
      case ctlList:
        pw = new QListWidget(pdlg);
        break;
      case ctlIcon: {
        QLabel *plIcon = new QLabel(pdlg);
        QPixmap pix = PixAstrologIconQt();
        // The resource sizes the icon too, so it scales with the rest.
        if (!pix.isNull())
          plIcon->setPixmap(pix.scaled(pctl->dx * dxBase / 4,
            pctl->dy * dyBase / 8, Qt::KeepAspectRatio,
            Qt::SmoothTransformation));
        plIcon->setAlignment(Qt::AlignCenter);
        pw = plIcon;
        break; }
      }
      if (pw == NULL)
        continue;
      if (plPend != NULL && pw != plPend &&
        pw->focusPolicy() != Qt::NoFocus) {
        plPend->setBuddy(pw);
        plPend = NULL;
      }
      // Give the widget the resource's own id as its Qt object name.
      // PwRcFindQt() looks controls up through the table below rather
      // than by object name, so nothing in the program needs this -- but
      // without it a control is not addressable from OUTSIDE the dialog
      // function at all, which means findChild() returns NULL and any
      // test that reaches for a field silently does nothing instead of
      // failing. Costs a string per control, once, at construction.
      if (pctl->szId != NULL && *pctl->szId)
        pw->setObjectName(QString::fromLatin1(pctl->szId));
      (*prgbuilt)[i].pctl = pctl;
      (*prgbuilt)[i].pw = pw;
    }

  // MEASURE FIRST, THEN LAY OUT ONCE. Every control's text is measured
  // against the box the resource gave it, and the widest overflow sets
  // one horizontal unit for the whole dialog. The dialog grows by the
  // same factor, so the layout keeps the resource's proportions and every
  // control keeps the dialog font at one size.
  //
  // Capped at 1.5, so a single pathological string cannot double a
  // dialog. Past it a label wraps and anything else is clipped by its
  // box -- visible, and therefore fixable, rather than silently shrunk.
  real rScale = 1.0;
  for (i = 0; i < cctl; i++) {
    CONST RCCTL *pctlM = PctlBuiltQt(prgbuilt, i);
    QWidget *pwM = (*prgbuilt)[i].pw;
    if (pwM == NULL || pctlM == NULL)
      continue;
    // LABELS ARE NOT MEASURED. They wrap, which is what Windows' static
    // text does, and letting one drive the scale is how the first
    // attempt at this took the graphics dialog from 887 to 1597 pixels
    // wide for the sake of "Atlas City Coloring:". What must not wrap --
    // a checkbox, a radio, a button, a group title -- is what sets it.
    if (pctlM->nType != ctlCheck && pctlM->nType != ctlRadio &&
      pctlM->nType != ctlButton && pctlM->nType != ctlGroup)
      continue;
    int dxInd = (pctlM->nType == ctlCheck || pctlM->nType == ctlRadio) ?
      pwM->style()->pixelMetric(QStyle::PM_IndicatorWidth) + 6 : 0;
    // A group box's own title sits in its top border, so it is measured
    // against the box's width the same way; its children are measured
    // separately and independently.
    rScale = Max(rScale, RRcTextRatioQt(pwM,
      QString(pctlM->szText).remove(QChar('&')),
      pctlM->dx * dxBase / 4 - dxInd));
  }
  if (rScale > 1.5)
    rScale = 1.5;
  dxBase = (int)((real)dxBase * rScale + 0.999);

  pdlg->setFixedSize(dxDlg * dxBase / 4, dyDlg * dyBase / 8);
  for (i = 0; i < cctl; i++) {
    CONST RCCTL *pctl = PctlBuiltQt(prgbuilt, i);
    QWidget *pw = (*prgbuilt)[i].pw;
    if (pw == NULL || pctl == NULL)
      continue;
    int dyCtl = pctl->dy * dyBase / 8;
    // A COMBOBOX's height in a resource is how far its list drops down
    // when opened, not how tall the closed control is -- taking it
    // literally gives a combo box a couple of hundred pixels high and
    // shoves everything below it off the dialog. Qt sizes its own.
    if (pctl->nType == ctlCombo)
      dyCtl = pw->sizeHint().height();
    // A combo and a one-line edit on the same row are one height, as they
    // are on Windows, where a closed combo is as tall as the 12 or 13
    // unit edit beside it. Sized separately they came out a few pixels
    // apart, and a row of them read as two columns that did not line up.
    if (pctl->nType == ctlCombo || (pctl->nType == ctlEdit && pctl->dy <= 14))
      for (int i2 = 0; i2 < cctl; i2++) {
        CONST RCCTL *pctl2 = PctlBuiltQt(prgbuilt, i2);
        QWidget *pw2 = (*prgbuilt)[i2].pw;
        if (pw2 == NULL || pctl2 == NULL || pctl2->y != pctl->y)
          continue;
        if (pctl2->nType == ctlCombo)
          dyCtl = Max(dyCtl, pw2->sizeHint().height());
        else if (pctl2->nType == ctlEdit && pctl2->dy <= 14 &&
          pctl->nType == ctlCombo)
          dyCtl = Max(dyCtl, pctl2->dy * dyBase / 8);
      }
    int dxCtl = pctl->dx * dxBase / 4;
    if (pctl->nType == ctlLabel || pctl->nType == ctlCheck ||
      pctl->nType == ctlRadio || pctl->nType == ctlButton) {
      // A checkbox or radio spends part of its width on the indicator.
      // Anything still over the box after the scale above is a label, and
      // it wraps rather than shrinking.
      int dxInd = (pctl->nType == ctlCheck || pctl->nType == ctlRadio) ?
        pw->style()->pixelMetric(QStyle::PM_IndicatorWidth) + 6 : 0;
      QLabel *plFit = qobject_cast<QLabel *>(pw);
      if (plFit != NULL && RRcTextRatioQt(pw,
        QString(pctl->szText).remove(QChar('&')), dxCtl - dxInd) > 1.0)
        plFit->setWordWrap(fTrue);
    }
    QLabel *plWrap = qobject_cast<QLabel *>(pw);
    if (plWrap != NULL && plWrap->wordWrap())
      dyCtl = Max(dyCtl, plWrap->heightForWidth(dxCtl));
    pw->setGeometry(pctl->x * dxBase / 4, pctl->y * dyBase / 8,
      dxCtl, dyCtl);
    if (pctl->nType == ctlIcon) {
      QPixmap pix = PixAstrologIconQt();
      if (!pix.isNull())
        ((QLabel *)pw)->setPixmap(pix.scaled(pctl->dx * dxBase / 4,
          pctl->dy * dyBase / 8, Qt::KeepAspectRatio,
          Qt::SmoothTransformation));
    }
  }
  // The arrow keys follow the layout; see MnemonicKeysQt for why that
  // has to be asked of each button and not of the dialog.
  // Not the radio buttons: an arrow inside a radio group moves the choice
  // with it, which is the button's own doing and Windows' too.
  for (QAbstractButton *pb : pdlg->findChildren<QAbstractButton *>())
    if (qobject_cast<QRadioButton *>(pb) == NULL)
      pb->installEventFilter(&filterMnemonic);
}

static void RcWireOkCancelQt(QDialog *pdlg, CONST QVector<RCBUILT> &rgbuilt)
{
  QPushButton *ppbOK = (QPushButton *)PwRcFindQt(rgbuilt, "IDOK");
  QPushButton *ppbCancel = (QPushButton *)PwRcFindQt(rgbuilt, "IDCANCEL");

  if (ppbOK != NULL) {
    ppbOK->setDefault(fTrue);
    QObject::connect(ppbOK, &QPushButton::clicked, pdlg, &QDialog::accept);
  }
  if (ppbCancel != NULL)
    QObject::connect(ppbCancel, &QPushButton::clicked, pdlg,
      &QDialog::reject);
}


// Wire a dialog's "Now" button: fill the six date and time fields with
// the present moment, expressed in the default chart's daylight and
// zone settings. The Transit and Progression dialogs carried
// byte-identical copies of this lambda. Filling Daylight and Zone too
// is not cosmetic: GetTimeNow() returns the present moment expressed in
// ciDefa's zone and daylight setting, while OK reads the zone out of
// these two boxes. Leave them holding the old chart's zone and "Now"
// produces a transit chart that is not now, out by the difference
// between the two. Windows sets all six in one SetEditSZOA() call
// (wdialog.cpp:2585 and 2718).

static void WireNowButtonQt(QDialog *pdlg, CONST QVector<RCBUILT> &rgbuilt,
  CONST char *szButton, QComboBox *pcbMon, QComboBox *pcbDay,
  QComboBox *pcbYea, QComboBox *pcbTim, QComboBox *pcbDst,
  QComboBox *pcbZon)
{
  QPushButton *ppbNow = (QPushButton *)PwRcFindQt(rgbuilt, szButton);

  if (ppbNow == NULL)
    return;
  QObject::connect(ppbNow, &QPushButton::clicked, pdlg,
    [pcbMon, pcbDay, pcbYea, pcbTim, pcbDst, pcbZon]() {
#ifdef TIMEFUNC
      char szN[cchSzMax];
      int monN, dayN, yeaN;
      real timN;

      GetTimeNow(&monN, &dayN, &yeaN, &timN, ciDefa.dst, ciDefa.zon);
      sprintf2(S(szN), "%.3s", szMonth[FValidMon(monN) ? monN : 1]);
      if (pcbMon != NULL) pcbMon->setEditText(szN);
      if (pcbDay != NULL) pcbDay->setEditText(QString::number(dayN));
      if (pcbYea != NULL) pcbYea->setEditText(QString::number(yeaN));
      if (pcbTim != NULL) pcbTim->setEditText(StrTimEditQt(timN));
      if (pcbDst != NULL)
        pcbDst->setEditText(SzDstEditQt(ciDefa.dst));
      if (pcbZon != NULL)
        pcbZon->setEditText(SzZoneEditQt(ciDefa.zon));
#endif
    });
}



// A checkbox in a transcribed dialog and the flag it edits. Extracted from
// the SetCheck/GetCheck pairs in Windows' own dialog handlers rather than
// worked out by hand, so the two builds cannot drift apart over which box
// controls what.
typedef struct {
  CONST char *szId;
  int nIdx;
  flag *pf;
  flag fInvert;   // The box shows the opposite of the flag.
} RCFLAG;

// qobject_cast, not a C cast, and only here for now. Everywhere else in
// this file a control's type is written next to the id by the same hand,
// so a mismatch is visible while reading; these two are driven by a
// TABLE, where the id is data and nothing local says what type it names.
// A row pointing at anything but a checkbox would reach setChecked()
// through the wrong type, which is undefined behaviour rather than a
// wrong answer -- and no audit here would see it: rc_lookup_audit checks
// that an id resolves to exactly one control, and rc_field_audit that it
// is wired to the right setting, neither that the control is the KIND the
// code then calls. qobject_cast returns NULL on a mismatch, which the
// existing guard already handles.
static QCheckBox *PcbRcFlagQt(CONST QVector<RCBUILT> &rgbuilt,
  CONST RCFLAG *pflag)
{
  return qobject_cast<QCheckBox *>(pflag->nIdx >= 0 ?
    PwRcFindIdxQt(rgbuilt, pflag->szId, pflag->nIdx) :
    PwRcFindQt(rgbuilt, pflag->szId));
}

static void RcLoadFlagsQt(CONST QVector<RCBUILT> &rgbuilt,
  CONST RCFLAG *rgflag, int cflag)
{
  for (int i = 0; i < cflag; i++) {
    QCheckBox *pcb = PcbRcFlagQt(rgbuilt, &rgflag[i]);
    if (pcb != NULL)
      pcb->setChecked((*rgflag[i].pf != 0) != (rgflag[i].fInvert != 0));
  }
}

static void RcStoreFlagsQt(CONST QVector<RCBUILT> &rgbuilt,
  CONST RCFLAG *rgflag, int cflag)
{
  for (int i = 0; i < cflag; i++) {
    QCheckBox *pcb = PcbRcFlagQt(rgbuilt, &rgflag[i]);
    if (pcb != NULL)
      *rgflag[i].pf = (pcb->isChecked() != (rgflag[i].fInvert != 0));
  }
}

#define CRcFlag(rg) (int)(sizeof(rg) / sizeof(RCFLAG))


// A dialog that stays on screen when OK is pressed, until the function
// that opened it goes out of scope. Windows validates inside IDOK and
// EnsureN() returns before EndDialog(), so a field out of range leaves the
// dialog up with everything typed into it; QDialog::exec() hides the
// dialog on its way out, and every dialog here that validated afterwards
// threw away all its fields over one typo. With this, a dialog reads and
// checks its fields after exec() as before, and on a bad one says
// "goto LAgain" to wait for OK or Cancel again.
class AstroDialogQt : public QDialog
{
public:
  AstroDialogQt(QWidget *pw) : QDialog(pw), ploop(NULL) {}

  int exec() override
  {
    QEventLoop evloop;

    setResult(Rejected);
    if (!isVisible()) {
      setWindowModality(Qt::ApplicationModal);
      show();
    }
    ploop = &evloop;
    evloop.exec(QEventLoop::DialogExec);
    ploop = NULL;
    return result();
  }

  void done(int n) override
  {
    if (ploop == NULL || n != Accepted)
      QDialog::done(n);
    else
      setResult(n);
    if (ploop != NULL)
      ploop->quit();
  }

private:
  QEventLoop *ploop;
};


// Windows' EnsureN(): complain about one out of range field and leave the
// dialog's values alone.
static void ErrorEnsureQt(QWidget *pw, int n, CONST char *szField)
{
  QMessageBox::warning(pw, szAppName,
    QString("The value %1 is not valid for the %2 field.")
    .arg(n).arg(szField));
}


// The real-valued fields' version. Windows' EnsureR() casts the value to
// int on the way into the message (extern.h:1169), so a user who typed
// "1.5" into Horizon Rotation was told "The value 1 is not valid" -- about
// a number they never entered. This build names the value it parsed; the
// wording stays this port's own, which already differs from Windows'
// ErrorEnsure().
static void ErrorEnsureRQt(QWidget *pw, real r, CONST char *szField)
{
  QMessageBox::warning(pw, szAppName,
    QString("The value %1 is not valid for the %2 field.")
    .arg(SzFormatRQt(r, -6)).arg(szField));
}


// One of the resource's radio groups: a run of drNN controls that are
// mutually exclusive and together pick a value. They are built ungrouped
// (see RcBuildDialogQt), so exclusivity is enforced here.
static void RcLoadRadioSzQt(CONST QVector<RCBUILT> &rgbuilt,
  CONST char *szId, int nFirst, int cRadio, int nValue)
{
  QButtonGroup *pgroup = NULL;

  for (int i = 0; i < cRadio; i++) {
    // qobject_cast for the same reason RcLoadFlagsQt() uses one: szId is
    // a PARAMETER here, so nothing local says what kind of control it
    // names, and the calls below are virtual. A wrong id would reach
    // them through the wrong type. The NULL guard that follows already
    // handles what a failed cast returns.
    QRadioButton *prb =
      qobject_cast<QRadioButton *>(PwRcFindIdxQt(rgbuilt, szId, nFirst + i));
    if (prb == NULL)
      continue;
    if (pgroup == NULL)
      pgroup = new QButtonGroup(prb->parentWidget());
    prb->setAutoExclusive(fTrue);
    pgroup->addButton(prb, i);
    prb->setChecked(i == nValue);
  }
}

static int NRcStoreRadioSzQt(CONST QVector<RCBUILT> &rgbuilt,
  CONST char *szId, int nFirst, int cRadio, int nDefault)
{
  for (int i = 0; i < cRadio; i++) {
    // qobject_cast for the same reason RcLoadFlagsQt() uses one: szId is
    // a PARAMETER here, so nothing local says what kind of control it
    // names, and the calls below are virtual. A wrong id would reach
    // them through the wrong type. The NULL guard that follows already
    // handles what a failed cast returns.
    QRadioButton *prb =
      qobject_cast<QRadioButton *>(PwRcFindIdxQt(rgbuilt, szId, nFirst + i));
    if (prb != NULL && prb->isChecked())
      return i;
  }
  return nDefault;
}

// Most groups are the plain "dr" run; Graphics Settings also has "drg".
static void RcLoadRadioQt(CONST QVector<RCBUILT> &rgbuilt, int nFirst,
  int cRadio, int nValue)
{
  RcLoadRadioSzQt(rgbuilt, "dr", nFirst, cRadio, nValue);
}

static int NRcStoreRadioQt(CONST QVector<RCBUILT> &rgbuilt, int nFirst,
  int cRadio, int nDefault)
{
  return NRcStoreRadioSzQt(rgbuilt, "dr", nFirst, cRadio, nDefault);
}


// Windows refuses before it ever puts up a file picker: DlgOpenChart and
// DlgSaveChart test these first and say so. The shared write path in
// io.cpp honours us.fNoWrite too, so nothing was actually written here
// either -- but only after the user had picked a name and been told
// nothing, which reads as the save silently failing. Refuse up front,
// with the wording Windows uses.

static flag FNoReadQt()
{
  if (!us.fNoRead)
    return fFalse;
  PrintWarning("File input is disabled.");
  return fTrue;
}


static flag FNoWriteQt()
{
  if (!us.fNoWrite)
    return fFalse;
  PrintWarning("File output is disabled.");
  return fTrue;
}


// Save the current chart to a file chosen via a standard file picker, the
// same way Windows' DlgSaveChart does for its "Save Chart" command.

// Append the format's extension when the typed name has none, which is
// what Windows' OPENFILENAME does through lpstrDefExt. Qt's
// getSaveFileName appends nothing, and a chart saved without ".as" is
// invisible to "Open Charts in Folder", which filters on it.
//
// In code rather than through a QFileDialog property, so it is the same
// on every platform; the native pickers are not.
//
// "Already has an extension" means a dot in the LAST path component, so
// a folder named "charts.old" holding a file typed as "june" still gets
// its suffix.

static QString StrDefaultSuffixQt(CONST QString &str, CONST char *szExt)
{
  int iSlash;

  if (str.isEmpty())
    return str;
  iSlash = Max(str.lastIndexOf(QChar('/')), str.lastIndexOf(QChar('\\')));
  if (str.lastIndexOf(QChar('.')) > iSlash)
    return str;
  return str + QChar('.') + QString::fromLatin1(szExt);
}

#ifdef QTTEST
QString StrDefaultSuffixTestQt(CONST QString &str, CONST char *szExt)
{
  return StrDefaultSuffixQt(str, szExt);
}

// The suite's stand-in for the file picker: while set, each save dialog
// takes its next name from the list instead of asking, and an empty list
// is a cancel.
flag s_fSaveFileTestQt = fFalse;
QStringList s_rgstrSaveFileTestQt;
#endif


// Ask for a file to save to, with the default extension added. The picker
// asks before replacing the file it was given, but adding the extension
// names a different file, and "june" typed over an existing june.gif
// replaced it without a word. So that one is asked about here, in the
// words of Windows' own dialog, whose default extension is added before
// its question; No goes back to the picker, as it does there.

// Each file picker family remembers the folder it was last used in, for
// this run: the Save Chart dialog comes up where a chart was last saved,
// Open Chart where one was last read, the map picker where a map was
// last read, and so on -- the families are keyed by the picker's title,
// which is a stable unique string per dialog, so Save Chart and Open
// Chart keep different places the way their menus differ. A run starts
// with an empty map, so a fresh session begins in the default place;
// this is deliberately not a setting, and writes nothing anywhere.
static QHash<QString, QString> s_hashLastDirQt;

static QString StrLastDirQt(CONST QString &qsTitle)
{
  return s_hashLastDirQt.value(qsTitle);
}

static void NoteLastDirQt(CONST QString &qsTitle, CONST QString &qsFile)
{
  QString qsDir = QFileInfo(qsFile).absolutePath();

  if (!qsDir.isEmpty())
    s_hashLastDirQt.insert(qsTitle, qsDir);
}

#ifdef QTTEST
void NoteLastDirTestQt(CONST char *szTitle, CONST QString &qsFile)
{
  NoteLastDirQt(QString(szTitle), qsFile);
}
#endif

// How many of a directory's files, newest first, the filename box's
// completer holds. The popup can show a screenful; a wider window on
// the recent past than that buys nothing per keystroke.
#define cFilesCompleteMax 200

// The filename box's completer over a bounded, flat list. The stock
// QFileDialog completer completes typed paths ("/tmp/a" -> files of
// /tmp) by walking its model's hierarchy, which a flat list does not
// have: the stock logic only engages for a real QFileSystemModel.
// splitPath and pathFromIndex restore the behavior on the list:
// complete the last component of what was typed, and rejoin a chosen
// completion with the directory in front of it.
class CompleterFileQt : public QCompleter
{
public:
  // The directory the list currently holds, so a fill happens once per
  // directory and not once per keystroke.
  QString strDirFilled;

  explicit CompleterFileQt(QObject *pparent = NULL) :
    QCompleter(pparent) {}

  QStringList splitPath(CONST QString &strPath) const override
  {
    int ich = Max(strPath.lastIndexOf(QChar('/')),
      strPath.lastIndexOf(QChar('\\')));

    return QStringList(strPath.mid(ich + 1));
  }

  QString pathFromIndex(CONST QModelIndex &idx) const override
  {
    QWidget *pw = widget();
    QLineEdit *pedit = qobject_cast<QLineEdit *>(pw);
    QString str = pedit != NULL ? pedit->text() : QString();
    int ich;

    if (!idx.isValid())
      return str;
    ich = Max(str.lastIndexOf(QChar('/')), str.lastIndexOf(QChar('\\')));
    return str.left(ich + 1) + idx.data().toString();
  }
};

// Fill the completer's list with a directory: every subdirectory's
// name, then the cFilesCompleteMax most recently modified files. The
// recency scan costs one stat per file and runs once per directory,
// never per keystroke; subdirectories need no stat at all. A directory
// that cannot be read is remembered as filled, so a name typed under a
// nonexistent folder does not rescan it every keystroke.
static void FillCompleterQt(CompleterFileQt *pcomp, CONST QString &qsDir)
{
  QStringListModel *pmodel = qobject_cast<QStringListModel *>(
    pcomp->model());
  QStringList rgstrDirs, rgstrFiles;
  QList<QPair<qint64, QString> > rgfile;
  QDir dir(qsDir);
  int i;

  pcomp->strDirFilled = qsDir;
  if (pmodel == NULL || qsDir.isEmpty() || !dir.exists())
    return;
  rgstrDirs = dir.entryList(QDir::AllDirs | QDir::Drives |
    QDir::NoDotAndDotDot);
  // Each time is read once, before the sort. A QFileInfo asks the disk again
  // for a file that was missing the last time, so comparing them directly
  // gave a file being replaced two answers within one sort, and std::sort()
  // ran off the front of the list and crashed.
  for (CONST QFileInfo &info : dir.entryInfoList(QDir::Files)) {
    QDateTime tim = info.lastModified();
    rgfile.append(qMakePair(tim.isValid() ? tim.toMSecsSinceEpoch() :
      (qint64)0, info.fileName()));
  }
  std::sort(rgfile.begin(), rgfile.end(),
    [](CONST QPair<qint64, QString> &a, CONST QPair<qint64, QString> &b) {
    return a.first > b.first;
  });
  for (i = 0; i < rgfile.size() && i < cFilesCompleteMax; i++)
    rgstrFiles.append(rgfile[i].second);
  pmodel->setStringList(rgstrDirs + rgstrFiles);
}

#ifdef QTTEST
flag FCompleterBoundedTestQt(CONST QObject *pw)
{
  return dynamic_cast<CONST CompleterFileQt *>(pw) != NULL;
}

void FillCompleterTestQt(QObject *pw, CONST QString &qsDir)
{
  FillCompleterQt(dynamic_cast<CompleterFileQt *>(pw), qsDir);
}
#endif

// The file pickers, sized to the window. The static QFileDialog helpers
// always build their own default-sized dialog, which on today's screens
// is a peephole -- the places sidebar truncates, and so does the file
// list. Every picker in this file goes through this instead, which sizes
// the dialog to the window it belongs to: a fraction of it, floors a
// small window cannot pull below, and the screen's cap above that, and
// dresses the innards: the list's columns, the sidebar, and the filename
// box's completer. Sizing is its own function so the suite can hold it
// to the floors without putting up a modal.
static void SizeFileDlgQt(QFileDialog *pdlg)
{
  QRect rcScreen = gi.qwind->screen()->availableGeometry();
  QTreeView *ptree;
  QListView *pside;
  QLineEdit *pedit;
  int i, dx;

  pdlg->resize(
    Max(760, Min(gi.qwind->width() * 3 / 5, rcScreen.width() * 4 / 5)),
    Max(540, Min(gi.qwind->height() * 3 / 5, rcScreen.height() * 4 / 5)));

  // The Name column stretches and the rest fit their contents, which is
  // what the detail view's defaults get wrong on a larger font: the
  // fixed columns were pixel widths from a smaller font, so Size, Type
  // and Date Modified each clipped to ellipses.
  ptree = pdlg->findChild<QTreeView *>(QString("treeView"));
  if (ptree != NULL) {
    QHeaderView *phead = ptree->header();

    phead->setSectionResizeMode(0, QHeaderView::Stretch);
    for (i = 1; i < phead->count(); i++)
      phead->setSectionResizeMode(i, QHeaderView::ResizeToContents);
  }

  // The places sidebar's width from its own labels' text, again so a
  // larger font does not truncate "Documents" to "Doc".
  pside = pdlg->findChild<QListView *>(QString("sidebar"));
  if (pside != NULL && pside->model() != NULL) {
    dx = 0;
    for (i = 0; i < pside->model()->rowCount(); i++) {
      QString qs = pside->model()->index(i, 0).data(Qt::DisplayRole).
        toString();
      dx = Max(dx, pside->fontMetrics().horizontalAdvance(qs));
    }
    pside->setFixedWidth(dx + pside->fontMetrics().height() +
      pside->iconSize().width() + 12);
  }

  // The filename box's completer completes against every entry of the
  // directory being typed into: type "/tmp/" into a busy tmp and every
  // keystroke afterwards waits on a model of thousands of files, a
  // popup of all of them, and a layout pass over both. It completes
  // against a bounded list instead: every subdirectory of the directory,
  // and the cFilesCompleteMax most recently modified files -- the files
  // you are most likely to be typing, and never more of them than the
  // popup can show. The list is fetched once per directory, when the
  // typed or navigated directory changes, and matching against a few
  // hundred names is microseconds. See CompleterFileQt for how the
  // stock QFileDialog completer's path logic survives the flat list.
  pedit = pdlg->findChild<QLineEdit *>(QString("fileNameEdit"));
  if (pedit != NULL) {
    CompleterFileQt *pcomp = new CompleterFileQt(pedit);

    pcomp->setModel(new QStringListModel(pcomp));
    pedit->setCompleter(pcomp);
    FillCompleterQt(pcomp, pdlg->directory().absolutePath());
    // Both things that change where completions come from: the dialog
    // navigating (double click into a folder), and a path typed into
    // the box, which does not navigate anywhere.
    QObject::connect(pdlg, &QFileDialog::directoryEntered, pcomp,
      [pcomp](CONST QString &qsDir) {
      if (pcomp->strDirFilled != qsDir)
        FillCompleterQt(pcomp, qsDir);
    });
    QObject::connect(pedit, &QLineEdit::textChanged, pcomp, [pcomp]() {
      QWidget *pw = pcomp->widget();
      QLineEdit *pedit = qobject_cast<QLineEdit *>(pw);
      QString str, strDir;
      int ich;

      if (pedit == NULL)
        return;
      str = pedit->text();
      ich = Max(str.lastIndexOf(QChar('/')), str.lastIndexOf(QChar('\\')));
      strDir = str.left(ich + 1);
      if (pcomp->strDirFilled != strDir)
        FillCompleterQt(pcomp, strDir);
    });
  }
}

#ifdef QTTEST
void SizeFileDlgTestQt(QFileDialog *pdlg)
{
  SizeFileDlgQt(pdlg);
}

// The pickers' per-family last-folder memory, for the suite to drive.
QString StrLastDirTestQt(CONST char *szTitle)
{
  return StrLastDirQt(QString(szTitle));
}
#endif

static QString StrSaveFileNameQt(CONST char *szTitle, CONST QString &qsStart,
  CONST QString &qsFilter, CONST char *szExt)
{
  QString qs, qsExt, qsDir = qsStart;

  // No start given, so the picker opens where this dialog family was
  // last used; an empty map value is the default place, as before.
  if (qsDir.isEmpty())
    qsDir = StrLastDirQt(QString(szTitle));

  loop {
#ifdef QTTEST
    if (s_fSaveFileTestQt)
      qs = s_rgstrSaveFileTestQt.isEmpty() ? QString() :
        s_rgstrSaveFileTestQt.takeFirst();
    else
#endif
    {
      QFileDialog dlg(gi.qwind, szTitle, qsDir, qsFilter);

      // Without this the picker is an Open dialog: its button says
      // "Open" and it replaces an existing file without a word, where
      // Windows asks (OFN_OVERWRITEPROMPT, xdata.cpp).
      dlg.setAcceptMode(QFileDialog::AcceptSave);
      SizeFileDlgQt(&dlg);
      qs = dlg.exec() == QDialog::Accepted &&
        !dlg.selectedFiles().isEmpty() ?
        dlg.selectedFiles()[0] : QString();
    }
    if (qs.isEmpty())
      return qs;
    qsExt = StrDefaultSuffixQt(qs, szExt);
    if (qsExt == qs || !QFileInfo::exists(qsExt) ||
      QMessageBox::question(gi.qwind, "Confirm Save As",
      QString("%1 already exists.\nDo you want to replace it?").arg(
      QFileInfo(qsExt).fileName()), QMessageBox::Yes | QMessageBox::No,
      QMessageBox::No) == QMessageBox::Yes) {
      NoteLastDirQt(szTitle, qsExt);
      return qsExt;
    }
    qsDir = qs;
  }
}


// The shared body of the Save dialogs: pick a file, default its suffix,
// and run the writer with the path cloned into is.szFileOut, warning on
// failure. The export family has its twin in ShowExportGraphicsDialogQt;
// this side stores the path for the -o handler's reuse, and passes the
// write format, which several of the dialogs select with (a wrapper
// that does not change it passes us.nWriteFormat back, a no-op).
// FCloneSz, like the -o switch handler: SzClone() with a plain
// assignment DROPPED whatever is.szFileOut already pointed at, so every
// Save Chart after the first leaked the previous path -- and
// invisibly, because SzClone() deliberately un-counts its own
// allocation, so the exit-time "not freed" check could not see it
// either. FCloneSz frees the old value before taking the new one.
// Cancelling does nothing, including to nWriteFormat.

static void SaveFileAsQt(CONST char *szTitle, CONST char *szStart,
  CONST char *szFilter, CONST char *szExt, int nWriteFormat,
  flag (*pfnWrite)(void), CONST char *szError)
{
  QString qs, qsStart;

  if (FNoWriteQt())
    return;
  qsStart = (szStart != NULL ? QString(szStart) : QString());
  qs = StrSaveFileNameQt(szTitle, qsStart,
    QString(szFilter) + ";;All Files (*)", szExt);
  if (qs.isEmpty())
    return;
  QByteArray ba = qs.toLocal8Bit();
  FCloneSz(ba.constData(), &is.szFileOut);
  us.nWriteFormat = nWriteFormat;
  if (!pfnWrite())
    QMessageBox::warning(gi.qwind, szAppName, szError);
}


void ShowSaveChartDialogQt()
{
  SaveFileAsQt("Save Chart", NULL, "Astrolog Files (*.as)", "as", 0,
    FOutputData, "Could not write that chart file.");
}


// Save Chart Positions, equivalent to Windows' "Save Chart Positions"
// (part of DlgSaveChart, cmdSavePositions): same mechanism as Save Chart
// above, but us.nWriteFormat is set to the *character* '0' rather than
// left at its default (integer) 0 -- FOutputData() branches on this to
// write calculated positions instead of full chart info.

void ShowSaveChartPositionsDialogQt()
{
  SaveFileAsQt("Save Chart Positions", NULL, "Astrolog Files (*.as)", "as",
    '0', FOutputData, "Could not write that chart file.");
}


// Save Program Settings, equivalent to Windows' "Save Program Settings"
// (cmdSaveSettings): writes the current configuration as an Astrolog
// switch file, the same format loaded back via -i0 or by placing it at
// DEFAULT_INFOFILE.

void ShowSaveSettingsDialogQt()
{
  SaveFileAsQt("Save Program Settings", DEFAULT_INFOFILE,
    "Astrolog Files (*.as)", "as", us.nWriteFormat, FOutputSettings,
    "Could not write that settings file.");
}


// Save Chart Exchange (AAF) / Quick*Chart / iCalendar formats, equivalent
// to Windows' cmdSaveAAF/cmdSaveQuick/cmdSaveCalendar (part of
// DlgSaveChart) -- each just a file picker into one already-portable
// FOutputXxxFile() function.

void ShowSaveAAFDialogQt()
{
  SaveFileAsQt("Save Chart Exchange Format", NULL,
    "Astrological Exchange Files (*.aaf)", "aaf", us.nWriteFormat,
    FOutputAAFFile, "Could not write that AAF file.");
}

void ShowSaveQuickDialogQt()
{
  SaveFileAsQt("Save Chart Quick*Chart Format", NULL,
    "Quick*Chart Files (*.qck)", "qck", us.nWriteFormat,
    FOutputQuickFile, "Could not write that Quick*Chart file.");
}

void ShowSaveCalendarDialogQt()
{
  SaveFileAsQt("Save Chart Calendar Format", NULL,
    "iCalendar Files (*.ics)", "ics", us.nWriteFormat,
    FOutputCalendarFile, "Could not write that iCalendar file.");
}


// Open Chart Background / Open World Map, equivalent to Windows'
// DlgOpenChart when wi.nDlgChart <= 0: load a bitmap into gi.bmpBack or
// gi.bmpWorld instead of loading a chart. Open Chart Background also
// turns on gi.fBmp (Use Detailed World Map's underlying flag) the same
// way Windows' cmdOpenBackground handler does; Open World Map doesn't.

void ShowOpenBackgroundDialogQt()
{
  if (FNoReadQt())
    return;
  QFileDialog dlg(gi.qwind, "Open Background",
    StrLastDirQt(QString("Open Background")),
    "Windows Bitmaps (*.bmp);;All Files (*)");

  dlg.setFileMode(QFileDialog::ExistingFile);
  SizeFileDlgQt(&dlg);
  QString qs = dlg.exec() != QDialog::Accepted ||
    dlg.selectedFiles().isEmpty() ? QString() : dlg.selectedFiles()[0];
  if (qs.isEmpty())
    return;
  NoteLastDirQt(QString("Open Background"), qs);
  QByteArray ba = qs.toLocal8Bit();
  if (!FLoadBmp(ba.constData(), &gi.bmpBack, fFalse)) {
    QMessageBox::warning(gi.qwind, szAppName, "Could not read that bitmap file.");
    return;
  }
  gi.fBmp = fTrue;
  RedrawQt();
}

void ShowOpenWorldDialogQt()
{
  if (FNoReadQt())
    return;
  QFileDialog dlg(gi.qwind, "Open World Map",
    StrLastDirQt(QString("Open World Map")),
    "Windows Bitmaps (*.bmp);;All Files (*)");

  dlg.setFileMode(QFileDialog::ExistingFile);
  SizeFileDlgQt(&dlg);
  QString qs = dlg.exec() != QDialog::Accepted ||
    dlg.selectedFiles().isEmpty() ? QString() : dlg.selectedFiles()[0];
  if (qs.isEmpty())
    return;
  NoteLastDirQt(QString("Open World Map"), qs);
  QByteArray ba = qs.toLocal8Bit();
  if (!FLoadBmp(ba.constData(), &gi.bmpWorld, fFalse)) {
    QMessageBox::warning(gi.qwind, szAppName, "Could not read that bitmap file.");
    return;
  }
  RedrawQt();
}


// Export the current chart as a graphics file, equivalent to what Windows'
// DlgSaveChart does for its Export Chart Bitmap/Metafile/PostScript/SVG/
// Wireframe commands. All five formats fall out of one shared mechanism:
// FActionX() (xscreen.cpp) -- the same function invoked for -Xb/-Xp/etc
// command line switches -- derives gi.fFile from whether gs.ft is set, and
// take its "write to gi.szFileOut instead of drawing to screen" path when
// it is, so setting gs.ft and calling it is really all that's needed.
// FActionX() only restores gs.xWin/yWin/nScale for some formats (not
// bitmap) since normally it's only ever called once per process, right
// before that process exits -- here it can be called many times in one
// running session, so save/restore all three unconditionally regardless,
// and re-render the on-screen chart afterward.
//
// fFileOut says whether the name also becomes is.szFileOut, the settings
// and chart output name. Windows' Save and Export dialog sets both
// (wdialog.cpp, after GetSaveFileName()); its Copy Chart case sets only
// gi.szFileOut, since the name is a temporary file that is deleted as soon
// as its contents are on the clipboard. Setting both from Copy left that
// deleted file's name behind as this build's output name.

static flag FExportChartQt(CONST char *szFile, int ft, flag fFileOut)
{
  int xWinSave = gs.xWin, yWinSave = gs.yWin, nScaleSave = gs.nScale;
  flag fGraphicsSave = us.fGraphics;
  flag f;

  if (fFileOut)
    FCloneSz(szFile, &is.szFileOut);
  FCloneSz(szFile, &gi.szFileOut);
  gs.ft = ft;
  us.fGraphics = fTrue;
  f = FActionX();
  gs.ft = ftNone;
  gi.fFile = fFalse;
  gs.xWin = xWinSave; gs.yWin = yWinSave; gs.nScale = nScaleSave;
  us.fGraphics = fGraphicsSave;
  RedrawQt();
  return f;
}

// szExt is the extension Windows' lpstrDefExt carries for this format,
// added when the typed name has none of its own. NULL means the caller
// works it out for itself, which only the bitmap does -- bmp or png,
// depending on gs.chBmpMode, the same branch DlgSaveChart takes.

#ifdef QTTEST
// The graphics export without the file picker, so the suite can exercise
// what the Export menu items do -- the same reason PrintChartToFileTestQt()
// exists in qtdriver.cpp.
flag FExportChartToFileTestQt(CONST char *szFile, int ft)
{
  return FExportChartQt(szFile, ft, fTrue);
}
#endif


static void ShowExportGraphicsDialogQt(CONST char *szTitle,
  CONST char *szFilter, int ft, CONST char *szExt)
{
  if (FNoWriteQt())
    return;
  QString qs = StrSaveFileNameQt(szTitle, QString(),
    QString(szFilter) + ";;All Files (*)", szExt != NULL ? szExt :
    (gs.chBmpMode != 'P' ? "bmp" : "png"));
  if (qs.isEmpty())
    return;
  QByteArray ba = qs.toLocal8Bit();
  if (!FExportChartQt(ba.constData(), ft, fTrue))
    QMessageBox::warning(gi.qwind, szAppName, "Could not write that file.");
}

// Note what this does NOT do: force gs.chBmpMode. Windows sets that to 'B'
// in exactly one place, cmdCopyBitmap (wdriver.cpp:1353), because a bitmap
// going onto the Windows clipboard has to be a real one; its Export Chart
// Bitmap leaves the setting alone and writes whatever File Settings' "Export
// Bitmaps in PNG Format" says. Setting it here instead meant this command
// could never write a PNG -- and silently turned that box off, since the
// extension two lines above and the writer both read the same field.
void ShowExportBitmapDialogQt()
{
  // Title, filter and extension all follow the setting, which is what
  // Windows' cmdSaveBitmap does in as many branches (wdialog.cpp:499).
  flag fPng = (gs.chBmpMode == 'P');

  ShowExportGraphicsDialogQt(fPng ? "Export Chart PNG Bitmap" :
    "Export Chart Bitmap", fPng ?
    "Portable Network Graphics (*.png)" : "Windows Bitmaps (*.bmp)",
    ftBmp, NULL);
}

// Generate Animation, which Windows does not have: see "Animated GIFs" in
// QT_GUI_PLAN.md. The dialog asks only what the settings cannot say -- the
// dates, the step, how the GIF plays and how big it is -- and every frame
// is the chart the window shows, stepped the way the Animate menu steps
// it: the second chart of a bi-wheel or transit chart, the transiting
// chart of a transit or progression, the chart itself otherwise
// (PciAnimate()). The frame count follows the fields as they are typed,
// and OK stays off while they describe no GIF that can be written.

typedef struct {
  QComboBox *pcbMon, *pcbDay, *pcbYea, *pcbTim;
} GIFDATEQT;

static CONST struct { int nUnit; CONST char *sz; } rggifunitQt[] = {
  {1, "Seconds"}, {2, "Minutes"}, {3, "Hours"}, {iAnimDay, "Days"},
  {5, "Months"}, {6, "Years"}, {7, "Decades"}, {8, "Centuries"},
  {9, "Millennia"}, {11, "1/10th Seconds"}, {12, "1/100th Seconds"},
  {13, "1/1000th Seconds"} };
#define cgifunitQt ((int)(sizeof(rggifunitQt)/sizeof(rggifunitQt[0])))

// The box a GIF is written behind: one bar for the charts rendered and one
// for the frames compressed and written, which trails it -- frames are
// compressed on worker threads, and rendering runs ahead of them as far as
// the queue's memory allows, so a short animation fills the first bar before
// the second has far to go. See FWriteGifFrame() in xdevice.cpp.
typedef struct {
  QDialog *pdlg;
  QProgressBar *rgppb[2];
  QLabel *rgplabel[2];
  QElapsedTimer tShown;   // Since the GIF started, for the delayed show.
  flag fCancel;
} GIFPROGQT;

static GIFPROGQT *s_pgpGifQt = NULL;
static QElapsedTimer s_timerGifQt;

// Called on the main thread after every frame renders, and while the last
// frames are compressed. Moving the bars and pumping events is kept to once
// every 50 ms, plus the first frame and the end: a frame can take a few
// milliseconds, and thousands of them each repainting the box was a cost of
// its own. The box itself waits 120 ms to appear, so a GIF quicker than that
// never flashes one; the cancel is still seen within 50 ms.

static flag FGifProgressQt(int iRender, int iWrite, int cFrame)
{
  GIFPROGQT *pgp = s_pgpGifQt;
  int rgn[2] = {iRender, iWrite}, i;

  if (pgp == NULL)
    return fTrue;
  if (iRender <= 1 || iWrite >= cFrame || s_timerGifQt.elapsed() >= 50) {
    for (i = 0; i < 2; i++) {
      pgp->rgppb[i]->setMaximum(cFrame);
      pgp->rgppb[i]->setValue(rgn[i]);
      pgp->rgplabel[i]->setText(QString("%1 of %2").arg(rgn[i]).arg(cFrame));
    }
    if (!pgp->pdlg->isVisible() && pgp->tShown.elapsed() >= 120)
      pgp->pdlg->show();
    QCoreApplication::processEvents();
    s_timerGifQt.start();
  }
  return !pgp->fCancel;
}

// Can the current chart be made into an animated GIF? Only a graphics
// chart, and only one whose animation moves time rather than spinning a
// map. The menu item greys out on the same test.

flag FCanGenerateGifQt()
{
  if (gi.nMode == 0 && us.fGraphics)
    gi.nMode = DetectGraphicsChartMode();
  return us.fGraphics && !FAnimateRotates();
}

static QComboBox *PcbGifFieldQt(QWidget *pw, CONST QStringList &rgstr,
  CONST QString &str)
{
  QComboBox *pcb = new QComboBox(pw);

  pcb->setEditable(true);
  pcb->addItems(rgstr);
  pcb->setEditText(str);
  // This dialog never reaches PrepareDialogQt(), so it gets here what
  // that gives every other combo: no completer, and no wheel changing a
  // value the pointer merely passed over.
  static NoComboWheelQt filter;
  TameEditComboQt(pcb);
  pcb->setFocusPolicy(Qt::StrongFocus);
  pcb->installEventFilter(&filter);
  return pcb;
}

static flag FGifDateQt(CONST GIFDATEQT &gd, int *mon, int *day, int *yea,
  real *tim)
{
  *mon = NParseSz(BaStrQt(gd.pcbMon->currentText()).constData(), pmMon);
  *day = NParseSz(BaStrQt(gd.pcbDay->currentText()).constData(), pmDay);
  *yea = NParseSz(BaStrQt(gd.pcbYea->currentText()).constData(), pmYea);
  *tim = RParseSz(BaStrQt(gd.pcbTim->currentText()).constData(), pmTim);
  return FValidMon(*mon) && FValidYea(*yea) && FValidDay(*day, *mon, *yea) &&
    FValidTim(*tim);
}

// Write an animated GIF behind a progress box. Nothing animates or redraws
// until it is done -- the box processes events between frames, while the
// frame's file state is still set -- and the chart is redrawn once after.

static flag FWriteGifQt(GA *pga, int cWrite)
{
  QDialog dlg(gi.qwind);
  GIFPROGQT gp;
  CONST char *rgsz[2] = {"Rendering charts:", "Compressing frames:"};
  CONST char *rgszName[2] = {"IDGIFRENDER", "IDGIFWRITE"};
  int grfSav = GrfHoldQt(), i;
  flag fOk;

  dlg.setWindowTitle("Writing Animated GIF");
  dlg.setObjectName("IDGIFPROGRESS");
  dlg.setWindowModality(Qt::WindowModal);
  QVBoxLayout *playout = new QVBoxLayout(&dlg);
  QGridLayout *pgrid = new QGridLayout();
  playout->addLayout(pgrid);
  gp.pdlg = &dlg;
  for (i = 0; i < 2; i++) {
    gp.rgppb[i] = new QProgressBar(&dlg);
    gp.rgppb[i]->setObjectName(rgszName[i]);
    gp.rgppb[i]->setRange(0, cWrite);
    gp.rgppb[i]->setValue(0);
    gp.rgppb[i]->setTextVisible(false);
    gp.rgppb[i]->setMinimumWidth(240);
    gp.rgplabel[i] = new QLabel(QString("0 of %1").arg(cWrite), &dlg);
    gp.rgplabel[i]->setObjectName(QString(rgszName[i]) + "N");
    pgrid->addWidget(new QLabel(rgsz[i], &dlg), i, 0);
    pgrid->addWidget(gp.rgppb[i], i, 1);
    pgrid->addWidget(gp.rgplabel[i], i, 2);
  }
  QDialogButtonBox *pbb = new QDialogButtonBox(QDialogButtonBox::Cancel,
    &dlg);
  pbb->button(QDialogButtonBox::Cancel)->setObjectName("IDCANCEL");
  playout->addWidget(pbb);
  gp.fCancel = fFalse;
  // Cancel, Escape and the close box all reject the box.
  QObject::connect(pbb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  QObject::connect(&dlg, &QDialog::rejected, [&gp]() { gp.fCancel = fTrue; });
  gp.tShown.start();

  s_pgpGifQt = &gp;
  pga->pfnProgress = FGifProgressQt;
  SetHoldQt(grfHoldAnim | grfHoldRedraw);
  fOk = FGenerateGif(pga);
  SetHoldQt(grfSav);
  s_pgpGifQt = NULL;
  dlg.hide();
  RedrawQt();
  // No box of its own on a failure: FGenerateGif() has already said what
  // went wrong, and a second box saying it again was one too many.
  return fOk;
}

// What Generate Animation remembers for the session, taken when OK is
// pressed: everything it asks, the dates included, so it reopens as it was
// last used. Until then Start is where the moving chart is as the dialog
// opens, and Stop is 30 steps on from it.
static GA s_gaGifLastQt;
static flag s_fGifLastQt = fFalse;

#ifdef QTTEST
void ForgetGifDialogTestQt()
{
  s_fGifLastQt = fFalse;
}

// The writer the dialog runs once a file is picked, for the suite.
flag FWriteGifTestQt(GA *pga, int cWrite)
{
  return FWriteGifQt(pga, cWrite);
}

// The dialog's frame count line, for the suite to read while it drives the
// dialog; empty when no Generate Animation dialog is open. And how many
// times it has been counted.
QString s_strGifCountQt;
int s_cGifRecountQt = 0;
#endif

void ShowGenerateGifDialogQt()
{
  QDialog dlg(gi.qwind);
  GIFDATEQT rggd[2];
  CI ciStart, ciStop;
  CONST CI *pciT;
  int nUnit, nCount, i, n;

  if (FNoWriteQt())
    return;
  if (!FCanGenerateGifQt()) {
    QMessageBox::information(gi.qwind, szAppName, us.fGraphics ?
      "This chart animates by rotating its map rather than by moving time, "
      "so it can't be made into an animated GIF." :
      "Animated GIFs are made from graphics charts. Show a graphics chart "
      "first.");
    return;
  }

  // The animation holds still while this is open: Start below is where the
  // moving chart is now, and a tick would leave it stale before OK.
  struct HOLDQT {
    int grfSav;
    HOLDQT() { grfSav = GrfHoldQt(); SetHoldQt(grfSav | grfHoldAnim); }
    ~HOLDQT() { SetHoldQt(grfSav); }
  } hold;

  // Start where the moving chart is now, stepping as the Animate menu is
  // set to, for 30 steps.
  nUnit = NAbs(gs.nAnim);
  if (nUnit == iAnimNow || !FBetween(nUnit, 1, 13))
    nUnit = iAnimDay;
  nCount = Max(NAbs(gi.nDir), 1);
  if (s_fGifLastQt) {
    nUnit = s_gaGifLastQt.nUnit;
    nCount = s_gaGifLastQt.nCount;
  }
  ciStart = ciStop = *PciAnimate();
  if (s_fGifLastQt) {
    ciStart.mon = s_gaGifLastQt.mon1; ciStart.day = s_gaGifLastQt.day1;
    ciStart.yea = s_gaGifLastQt.yea1; ciStart.tim = s_gaGifLastQt.tim1;
    ciStop.mon = s_gaGifLastQt.mon2; ciStop.day = s_gaGifLastQt.day2;
    ciStop.yea = s_gaGifLastQt.yea2; ciStop.tim = s_gaGifLastQt.tim2;
  } else
    StepAnimateCi(&ciStop, nUnit, nCount * 30);

  dlg.setWindowTitle("Generate Animation");
  QVBoxLayout *playout = new QVBoxLayout(&dlg);
  QGridLayout *pgrid = new QGridLayout();
  playout->addLayout(pgrid);
  for (i = 0; i < 2; i++) {
    pciT = i == 0 ? &ciStart : &ciStop;
    QLabel *plabel = new QLabel(i == 0 ? "&Start:" : "S&top:", &dlg);
    rggd[i].pcbMon = PcbGifFieldQt(&dlg, RgstrMonthQt(),
      szMonth[FValidMon(pciT->mon) ? pciT->mon : 1]);
    rggd[i].pcbDay = PcbGifFieldQt(&dlg, RgstrDayQt(),
      QString::number(pciT->day));
    rggd[i].pcbYea = PcbGifFieldQt(&dlg, RgstrYearQt(),
      QString::number(pciT->yea));
    rggd[i].pcbTim = PcbGifFieldQt(&dlg, RgstrTimeQt(),
      StrTimEditQt(pciT->tim));
    rggd[i].pcbMon->setObjectName(i == 0 ? "IDGIFMON1" : "IDGIFMON2");
    rggd[i].pcbDay->setObjectName(i == 0 ? "IDGIFDAY1" : "IDGIFDAY2");
    rggd[i].pcbYea->setObjectName(i == 0 ? "IDGIFYEA1" : "IDGIFYEA2");
    rggd[i].pcbTim->setObjectName(i == 0 ? "IDGIFTIM1" : "IDGIFTIM2");
    plabel->setBuddy(rggd[i].pcbMon);
    pgrid->addWidget(plabel, i, 0);
    pgrid->addWidget(rggd[i].pcbMon, i, 1);
    pgrid->addWidget(rggd[i].pcbDay, i, 2);
    pgrid->addWidget(rggd[i].pcbYea, i, 3);
    pgrid->addWidget(rggd[i].pcbTim, i, 4);
  }

  QLabel *plabelStep = new QLabel("Ste&p:", &dlg);
  QSpinBox *pspCount = new QSpinBox(&dlg);
  pspCount->setObjectName("IDGIFCOUNT");
  pspCount->setRange(1, 32000);
  pspCount->setValue(nCount);
  QComboBox *pcbUnit = new QComboBox(&dlg);
  pcbUnit->setObjectName("IDGIFUNIT");
  for (i = 0; i < cgifunitQt; i++) {
    pcbUnit->addItem(rggifunitQt[i].sz);
    if (rggifunitQt[i].nUnit == nUnit)
      pcbUnit->setCurrentIndex(i);
  }
  plabelStep->setBuddy(pspCount);
  pgrid->addWidget(plabelStep, 2, 0);
  pgrid->addWidget(pspCount, 2, 1);
  pgrid->addWidget(pcbUnit, 2, 2, 1, 2);

  QLabel *plabelDelay = new QLabel("Frame &delay:", &dlg);
  QSpinBox *pspDelay = new QSpinBox(&dlg);
  // The file holds hundredths of a second, and 2 is the fastest a GIF
  // really plays; see FGenerateGif().
  pspDelay->setRange(20, 32000);
  pspDelay->setSingleStep(10);
  pspDelay->setSuffix(" msec");
  pspDelay->setObjectName("IDGIFDELAY");
  pspDelay->setValue(s_fGifLastQt ? s_gaGifLastQt.nDelay :
    (FValidTimer(NAnimDelayQt()) ? NAnimDelayQt() : 100));
  plabelDelay->setBuddy(pspDelay);
  pgrid->addWidget(plabelDelay, 3, 0);
  pgrid->addWidget(pspDelay, 3, 1, 1, 2);

  QLabel *plabelSize = new QLabel("Si&ze:", &dlg);
  QSpinBox *pspX = new QSpinBox(&dlg), *pspY = new QSpinBox(&dlg);
  pspX->setRange(BITMAPX1, BITMAPX);
  pspY->setRange(BITMAPY1, BITMAPY);
  pspX->setObjectName("IDGIFX");
  pspY->setObjectName("IDGIFY");
  pspX->setValue(s_fGifLastQt ? s_gaGifLastQt.xWin :
    (gs.xWin > 0 ? gs.xWin : DEFAULTX));
  pspY->setValue(s_fGifLastQt ? s_gaGifLastQt.yWin :
    (gs.yWin > 0 ? gs.yWin : DEFAULTY));
  plabelSize->setBuddy(pspX);
  pgrid->addWidget(plabelSize, 4, 0);
  pgrid->addWidget(pspX, 4, 1);
  pgrid->addWidget(new QLabel("by", &dlg), 4, 2, Qt::AlignCenter);
  pgrid->addWidget(pspY, 4, 3);

  QCheckBox *pcbLoop = new QCheckBox("&Loop forever", &dlg);
  pcbLoop->setObjectName("IDGIFLOOP");
  pcbLoop->setChecked(s_fGifLastQt ? s_gaGifLastQt.fLoop : fTrue);
  pgrid->addWidget(pcbLoop, 5, 1, 1, 3);
  // Forward to the stop date, then back through the same frames to one
  // short of the start, so the loop joins up without a doubled frame.
  QCheckBox *pcbBounce = new QCheckBox("&Back and forth", &dlg);
  pcbBounce->setObjectName("IDGIFBOUNCE");
  pcbBounce->setChecked(s_fGifLastQt ? s_gaGifLastQt.fBounce : fTrue);
  pgrid->addWidget(pcbBounce, 6, 1, 1, 3);
  // A saved setting, not a choice for the session: -YXgt. 0 is every core
  // the machine has, and is shown as such rather than as this machine's
  // count, so a settings file carried to a bigger machine uses all of its
  // cores. A count saved on a bigger machine is kept, not clipped by merely
  // opening the box.
  QLabel *plabelThread = new QLabel("T&hreads:", &dlg);
  QSpinBox *pspThread = new QSpinBox(&dlg);
  pspThread->setObjectName("IDGIFTHREADS");
  pspThread->setRange(0, Max(NGifThreadMax(), gs.nGifThread));
  pspThread->setSpecialValueText("All cores");
  pspThread->setValue(gs.nGifThread);
  plabelThread->setBuddy(pspThread);
  // The date boxes got this in PcbGifFieldQt(); the spin boxes and the
  // unit list are fields the wheel changes just the same.
  {
    static NoComboWheelQt filterGif;
    QList<QWidget *> rgpw;
    for (QAbstractSpinBox *psp : dlg.findChildren<QAbstractSpinBox *>())
      rgpw << psp;
    rgpw << pcbUnit;
    for (QWidget *pw : rgpw) {
      pw->setFocusPolicy(Qt::StrongFocus);
      pw->installEventFilter(&filterGif);
    }
  }
  pgrid->addWidget(plabelThread, 7, 0);
  pgrid->addWidget(pspThread, 7, 1, 1, 2);

  QLabel *plabelCount = new QLabel(&dlg);
  playout->addWidget(plabelCount);
  QDialogButtonBox *pbb = new QDialogButtonBox(QDialogButtonBox::Ok |
    QDialogButtonBox::Cancel, &dlg);
  pbb->button(QDialogButtonBox::Ok)->setObjectName("IDOK");
  pbb->button(QDialogButtonBox::Cancel)->setObjectName("IDCANCEL");
  playout->addWidget(pbb);
  QObject::connect(pbb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  QObject::connect(pbb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

  auto fnFill = [&](GA *pga) -> int {
    *pga = GA();
    if (!FGifDateQt(rggd[0], &pga->mon1, &pga->day1, &pga->yea1, &pga->tim1))
      return -2;
    if (!FGifDateQt(rggd[1], &pga->mon2, &pga->day2, &pga->yea2, &pga->tim2))
      return -3;
    pga->nCount = pspCount->value();
    pga->nUnit = rggifunitQt[Max(pcbUnit->currentIndex(), 0)].nUnit;
    pga->nDelay = pspDelay->value();
    pga->fLoop = pcbLoop->isChecked();
    pga->fBounce = pcbBounce->isChecked();
    pga->xWin = pspX->value();
    pga->yWin = pspY->value();
    return NGifFrameCount(pga);
  };
  auto fnRecount = [&]() {
    GA ga;
    int c = fnFill(&ga);
    int cWrite = ga.fBounce && c > 1 ? 2*c - 2 : c;
    QString str;

    if (c == -2)
      str = "The start date or time isn't valid.";
    else if (c == -3)
      str = "The stop date or time isn't valid.";
    else if (c < 1)
      str = "That step doesn't move the chart.";
    else if (c > cGifFrameMax || cWrite > cGifFrameMax)
      str = QString("More than %1 frames; use a larger step.").arg(
        cGifFrameMax);
    else
      // At the delay the file stores, not the one typed: FGenerateGif()
      // rounds it to hundredths of a second, and to no less than 2.
      str = QString("%1 frame%2, playing for %3 seconds.").arg(cWrite).arg(
        cWrite == 1 ? "" : "s").arg((double)cWrite *
        Max((ga.nDelay + 5) / 10, 2) / 100.0, 0, 'f', 1);
    plabelCount->setText(str);
#ifdef QTTEST
    s_strGifCountQt = str;
    s_cGifRecountQt++;
#endif
    pbb->button(QDialogButtonBox::Ok)->setEnabled(c >= 1 &&
      c <= cGifFrameMax && cWrite <= cGifFrameMax);
  };
  // Counting steps the chart a frame at a time, and a small unit over a
  // long range is thousands of AddTime() calls a frame -- a third of a
  // second, measured. So a run of keystrokes counts once, after the last,
  // and OK waits for it.
  QTimer tRecount;
  tRecount.setSingleShot(true);
  tRecount.setInterval(150);
  QObject::connect(&tRecount, &QTimer::timeout, &dlg, fnRecount);
  // OK is not disabled while a count is pending: a disabled default
  // button swallows Enter, so a year typed and Enter pressed inside the
  // 150 ms did nothing at all. OK finishes the count itself instead, and
  // closes only if the count allows it.
  auto fnUpdate = [&]() {
    tRecount.start();
  };
  QObject::disconnect(pbb, &QDialogButtonBox::accepted, &dlg, NULL);
  QObject::connect(pbb, &QDialogButtonBox::accepted, &dlg, [&]() {
    if (tRecount.isActive()) {
      tRecount.stop();
      fnRecount();
    }
    if (pbb->button(QDialogButtonBox::Ok)->isEnabled())
      dlg.accept();
  });
  for (i = 0; i < 2; i++) {
    QObject::connect(rggd[i].pcbMon, &QComboBox::editTextChanged, &dlg,
      fnUpdate);
    QObject::connect(rggd[i].pcbDay, &QComboBox::editTextChanged, &dlg,
      fnUpdate);
    QObject::connect(rggd[i].pcbYea, &QComboBox::editTextChanged, &dlg,
      fnUpdate);
    QObject::connect(rggd[i].pcbTim, &QComboBox::editTextChanged, &dlg,
      fnUpdate);
  }
  QObject::connect(pspCount, QOverload<int>::of(&QSpinBox::valueChanged),
    &dlg, fnUpdate);
  QObject::connect(pspDelay, QOverload<int>::of(&QSpinBox::valueChanged),
    &dlg, fnUpdate);
  QObject::connect(pcbUnit, QOverload<int>::of(&QComboBox::currentIndexChanged),
    &dlg, fnUpdate);
  QObject::connect(pcbBounce, &QCheckBox::toggled, &dlg, fnUpdate);
  fnRecount();

  n = dlg.exec();
#ifdef QTTEST
  s_strGifCountQt.clear();
#endif
  if (n != QDialog::Accepted)
    return;
  GA ga;
  n = fnFill(&ga);
  if (n < 1 || n > cGifFrameMax)
    return;
  s_gaGifLastQt = ga;
  s_fGifLastQt = fTrue;
  gs.nGifThread = pspThread->value();
  if (ga.fBounce && n > 1)
    n = 2*n - 2;
  if (n > cGifFrameMax)
    return;
  QString qs = StrSaveFileNameQt("Save Animated GIF", QString(),
    "GIF Images (*.gif);;All Files (*)", "gif");
  if (qs.isEmpty())
    return;
  QByteArray ba = qs.toLocal8Bit();
  ga.szFile = ba.data();
  FWriteGifQt(&ga, n);
}

void ShowExportMetafileDialogQt()
{
  ShowExportGraphicsDialogQt("Export Chart Metafile",
    "Windows Metafiles (*.wmf)", ftWmf, "wmf");
}

void ShowExportPSDialogQt()
{
  ShowExportGraphicsDialogQt("Export Chart PostScript",
    "PostScript Files (*.eps *.ps)", ftPS, "eps");
}

void ShowExportSVGDialogQt()
{
  ShowExportGraphicsDialogQt("Export Chart SVG",
    "Scalable Vector Graphics (*.svg)", ftSVG, "svg");
}

void ShowExportWireDialogQt()
{
  ShowExportGraphicsDialogQt("Export Chart Wireframe",
    "Daedalus Wireframes (*.dw)", ftWire, "dw");
}


// Copy Vector Format (Metafile/PostScript/SVG/Wireframe), equivalent to
// Windows' cmdCopyPicture/cmdCopyPS/cmdCopySVG/cmdCopyWire: the same
// FExportChartQt() mechanism as the Export Vector Format menu above, to a
// scratch file that gets put on the clipboard and deleted instead of one
// the user chose to keep. PostScript/SVG/Wireframe are text formats, so
// plain text on the clipboard is directly useful (e.g. pasting the SVG
// source into a text editor); SVG also gets image/svg+xml set alongside,
// for apps that can paste it as an actual image. Metafile (a binary
// Windows format) has no broadly supported Linux clipboard equivalent, so
// it only gets the image/x-wmf MIME type, useful to the few apps that
// recognize it and otherwise harmless.

static void CopyChartVectorQt(int ft, CONST char *szMime)
{
  // Windows starts its cmdCopyBitmap/Picture/PS/SVG/Wire case with
  // "if (us.fNoWrite) break;" (wdriver.cpp:1338) and this port did not,
  // so a build locked down with "-0o" still created the temp file below
  // before failing deeper in. Nothing survived it -- BeginFileX() refuses
  // to open the output -- so there is no separately observable difference
  // and no test to write for it; the point is that a switch meaning "no
  // file output" should not reach a file creation at all.
  //
  // Copy Chart Text is deliberately NOT guarded, here or on Windows:
  // cmdCopyText sits above that line, in its own case.
  if (FNoWriteQt())
    return;
  // See PasteChartQt() in qtdriver.cpp: QTemporaryFile rather than
  // mkstemp into a hardcoded "/tmp", so this works off POSIX too.
  QTemporaryFile tmp(QDir::tempPath() + "/astrolog-qt-copy-XXXXXX");
  if (!tmp.open())
    return;
  QByteArray baTemp = tmp.fileName().toLocal8Bit();
  char *szTemp = baTemp.data();
  tmp.close();

  if (FExportChartQt(szTemp, ft, fFalse)) {
    QFile file(szTemp);
    if (file.open(QIODevice::ReadOnly)) {
      QByteArray ba = file.readAll();
      file.close();
      QMimeData *pmime = new QMimeData();
      if (ft != ftWmf)
        pmime->setText(QString::fromUtf8(ba));
      if (szMime != NULL)
        pmime->setData(szMime, ba);
      QApplication::clipboard()->setMimeData(pmime);
    }
  }
}

void CopyChartMetafileQt() { CopyChartVectorQt(ftWmf, "image/x-wmf"); }
void CopyChartPSQt()       { CopyChartVectorQt(ftPS, NULL); }
void CopyChartSVGQt()      { CopyChartVectorQt(ftSVG, "image/svg+xml"); }
void CopyChartWireQt()     { CopyChartVectorQt(ftWire, NULL); }


// Export the chart's text output (the same plain-text listing the -o0
// command line switch writes) to a file, equivalent to Windows' Export
// Chart Text Output. Text-mode chart output is a wholly separate rendering
// path from the graphics one (Action(), astrolog.cpp: "if (us.fGraphics)
// FActionX(); else PrintChart();"), driven by is.S/is.szFileScreen instead
// of gi.qpaint -- so unlike the graphics exports above, this doesn't (and
// can't) go through RedrawQt()/DrawChartX(). Calling Action() directly
// reuses that path exactly as the -o0/-os command line switches do; since
// the destination is a file, not the screen, this doesn't need the
// still-undesigned on-screen text display QT is missing (see the Help
// menu's list actions).

// Title, filter and extension, all three of which Windows switches on
// us.fTextHTML (wdialog.cpp, cmdSaveText). Only the extension did here, so
// choosing "Export as HTML" in File Settings still opened a picker titled
// "Export Chart Text" filtered to "*.txt" -- which hides the .htm files
// already in the folder.

CONST char *SzExportTextTitleQt(void)
{
  return !us.fTextHTML ? "Export Chart Text" : "Export Chart HTML Text";
}

CONST char *SzExportTextFilterQt(void)
{
  return !us.fTextHTML ? "Text Files (*.txt);;All Files (*)" :
    "HTML Files (*.htm);;All Files (*)";
}

CONST char *SzExportTextExtQt(void)
{
  return !us.fTextHTML ? "txt" : "htm";
}

void ShowExportTextDialogQt()
{
  if (FNoWriteQt())
    return;
  QString qs = StrSaveFileNameQt(SzExportTextTitleQt(), QString(),
    SzExportTextFilterQt(), SzExportTextExtQt());
  if (qs.isEmpty())
    return;
  QByteArray ba = qs.toLocal8Bit();
  // us.fTextHTML is passed through rather than forced, so the File
  // Settings "Export as HTML" choice still decides.
  CaptureTextToFileQt(ba.constData(), us.fTextHTML);
}


// File settings, equivalent to Windows' DlgFile. A curated subset of
// Windows' full field list -- skipped: "Export Bitmaps from Window
// Content" (wi.fBmpWindow), the antialias detail level (wi.nAntialias --
// note the antialias toggle itself, gs.fAntialias, is already exposed via
// Graphics > Chart Effects > Antialias Lines, just not this intensity
// knob), and "Don't Show Popup Messages" (wi.fNoPopup) -- all three live
// in the Win32-only WI struct.

// File Settings, transcribed from dlgFile.

void ShowFileSettingsDialogQt()
{
  CONST RCFLAG rgflag[] = {
    {"dxFi_YOO", -1, &us.fSmartSave, fFalse},
    {"dxFi_kh",  -1, &us.fTextHTML,  fFalse},
    {"dxFi_Yo",  -1, &us.fWriteOld,  fFalse} };
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  char sz[cchSzMax];
  int nwx, i;
  real rI;

  dlg.setWindowTitle(szTitleFile);
  RcBuildDialogQt(&dlg, rgctlFile, cctlFile, dxFile, dyFile, &rgbuilt);
  RcLoadFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));

  // These three read something other than a plain flag.
  QCheckBox *pcbBmpP = (QCheckBox *)PwRcFindQt(rgbuilt, "dxFi_Xbp");
  QCheckBox *pcbPS = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxFi_Xp", 0);
  QCheckBox *pcbFont = (QCheckBox *)PwRcFindQt(rgbuilt, "dxFi_YXf");
  QCheckBox *pcbBack = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxFi_XI", 0);
  QCheckBox *pcbBmpWin = (QCheckBox *)PwRcFindQt(rgbuilt, "dxFi_Wb");
  QCheckBox *pcbNoPop = (QCheckBox *)PwRcFindQt(rgbuilt, "dxFi_Wt");
  if (pcbBmpP != NULL)  pcbBmpP->setChecked(gs.chBmpMode == 'P');
  if (pcbPS != NULL)    pcbPS->setChecked(!gs.fPSComplete);
  if (pcbFont != NULL)  pcbFont->setChecked(gs.nFontAll > 0);
  if (pcbBack != NULL)  pcbBack->setChecked(!gs.fBackDraw);
  if (pcbBmpWin != NULL) pcbBmpWin->setChecked(FBmpWindowQt());
  if (pcbNoPop != NULL) pcbNoPop->setChecked(FNoPopupQt());

  QLineEdit *peAnti = (QLineEdit *)PwRcFindQt(rgbuilt, "deFi_Wx");
  QLineEdit *peThick = (QLineEdit *)PwRcFindQt(rgbuilt, "deFi_YXx");
  QLineEdit *peADB = (QLineEdit *)PwRcFindQt(rgbuilt, "deFi_Y5i");
  QLineEdit *peInchX = (QLineEdit *)PwRcFindQt(rgbuilt, "deFi_YXp0_x");
  QLineEdit *peInchY = (QLineEdit *)PwRcFindQt(rgbuilt, "deFi_YXp0_y");
  QComboBox *pcbPct = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dcFi_XI", 1);
  if (peAnti != NULL)  peAnti->setText(QString::number(NAntialiasQt()));
  if (peThick != NULL) peThick->setText(QString::number(gs.nThickAdjust));
  if (peADB != NULL)   peADB->setText(
    QString::fromLocal8Bit(FSzSet(us.szADB) ? us.szADB : ""));
  if (peInchX != NULL) peInchX->setText(SzLength(gs.xInch));
  if (peInchY != NULL) peInchY->setText(SzLength(gs.yInch));
  if (pcbPct != NULL) {
    QStringList rgstr;
    for (i = 25; i <= 100; i += 25)
      rgstr << QString::number(i);
    FillComboQt(pcbPct, SzFormatRQt(gs.rBackPct, -3), rgstr);
  }
  RcLoadRadioQt(rgbuilt, 1, 3,
    gs.nOrient == 0 ? 2 : (gs.nOrient > 0 ? 0 : 1));

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  nwx = peAnti != NULL ? NFieldQt(peAnti->text()) : NAntialiasQt();
  rI = pcbPct != NULL ?
    RFromSz(BaStrQt(pcbPct->currentText()).constData()) : gs.rBackPct;
  if (!FValidAntialias(nwx)) { ErrorEnsureQt(&dlg, nwx, "antialias"); goto LAgain; }
  if (!FValidBackPct(rI))    { ErrorEnsureRQt(&dlg, rI, "background transparency"); goto LAgain; }

  RcStoreFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));
  if (pcbBmpP != NULL) {
    if (pcbBmpP->isChecked())
      gs.chBmpMode = 'P';
    else if (gs.chBmpMode == 'P')
      gs.chBmpMode = 'B';
  }
  if (pcbPS != NULL)     gs.fPSComplete = !pcbPS->isChecked();
  if (pcbBack != NULL)   gs.fBackDraw = !pcbBack->isChecked();
  if (pcbBmpWin != NULL) SetBmpWindowQt(pcbBmpWin->isChecked());
  if (pcbNoPop != NULL)  SetNoPopupQt(pcbNoPop->isChecked());
  // One box turns every font choice on or off together, remembering what
  // they were so it can put them back.
  if (pcbFont != NULL) {
    gs.nFontAll = pcbFont->isChecked() * gi.nFontPrev;
    gs.nFontTxt = gs.nFontAll / 0x100000;
    gs.nFontSig = (gs.nFontAll / 0x10000) % 0x10;
    gs.nFontHou = (gs.nFontAll / 0x1000) % 0x10;
    gs.nFontObj = (gs.nFontAll / 0x100) % 0x10;
    gs.nFontAsp = (gs.nFontAll / 0x10) % 0x10;
    gs.nFontNak = gs.nFontAll % 0x10;
  }
  if (nwx <= 0)
    gs.fAntialias = fFalse;
  else
    SetAntialiasQt(nwx);
  if (peThick != NULL) gs.nThickAdjust = NFieldQt(peThick->text());
  gs.rBackPct = rI;
  if (peADB != NULL) {
    // A file name: the system encoding, not "-Ya". See StrSzQt().
    sprintf2(S(sz), "%s", peADB->text().toLocal8Bit().constData());
    FCloneSz(sz, &us.szADB);
  }
  // Only a size the user changed is read back. The field shows two
  // decimals, in centimetres when distances are metric, so parsing an
  // untouched one moved the paper a little on every OK.
  if (peInchX != NULL && peInchX->text() != SzLength(gs.xInch))
    gs.xInch = RParseSz(BaStrQt(peInchX->text()).constData(), pmLength);
  if (peInchY != NULL && peInchY->text() != SzLength(gs.yInch))
    gs.yInch = RParseSz(BaStrQt(peInchY->text()).constData(), pmLength);
  i = NRcStoreRadioQt(rgbuilt, 1, 3, 2);
  gs.nOrient = (i == 2 ? 0 : (i == 0 ? 1 : -1));
  RedrawQt();
}


// Label lists for the Graphics Settings dialog below. Windows has these in
// wdialog.cpp, which isn't compiled into the QT build, so they're
// duplicated here rather than shared -- keep in sync with the originals if
// upstream ever adds a wheel decoration / fill / city coloring mode.

static CONST char *rgszCityColorQt[6] = {"None", "Region", "Region+State",
  "Generic Zone", "Current Zone", "Rainbow"};
static CONST char *rgszWheelCornerQt[7] = {"None", "Spider Web",
  "Moire Pattern", "Rays 1", "Rays 1,2", "Rays 12345", "Hearts"};
// Windows lists wheel corner types in this order rather than array order,
// so the combo shows the same sequence a Windows user would expect. The
// value stored is still the index into rgszWheelCornerQt[].
static CONST int rgiWheelCornerOrderQt[7] = {0, 1, 2, 6, 3, 4, 5};
// Mirrors rgszFontDisp[] in wdialog.cpp, which is Windows-only. These are
// the names shown to the user; rgszFontName[] (xdata.cpp, portable) holds
// the family names actually looked up when drawing.
static CONST char *rgszFontDispQt[cFont] = {szAppNameCore, "Wingdings",
  "Astro", "Enigma", "Hamburg", "Astronomicon", "StarFont",
  "StarFont Serif", "Hank's Nakshatra", "Arial", "Courier New", "Consolas",
  "Lucida", "Cascadia"};
// The order Windows' own match loop (wdialog.cpp:3050) tries them in,
// written out as data. Its index variable walks 2, 0, 1, 3, 4, ... by
// arithmetic ("Astro" before "Astrolog"/"Astronomicon", everything else
// in list order); this table says that in one glance instead.
static CONST int rgnFontOrderQt[cFont] = {2, 0, 1, 3, 4, 5, 6, 7, 8, 9,
  10, 11, 12, 13};

static CONST char *rgszDecaFillQt[8] = {"None", "Standard", "Rainbow RGB",
  "Rainbow RYB", "Ruler Sign", "Ruler House", "7 Rays Sign", "7 Rays House"};


// Graphics settings, equivalent to Windows' DlgGraphics. Note several of
// these overlap menu items already built (Character Scale submenu, Map
// Orientation submenu, Modify Chart) -- that's deliberate and matches
// Windows: the menu items step values coarsely, while this dialog is where
// an exact value gets typed in. Windows' DlgGraphics sets wi.fMenuAll on
// the way out so those menus come back in step, and RedoMenuQt() at the
// end of this one does the same job: a scale of 250 typed here leaves all
// four Character Scale entries unchecked, which is what it should look
// like and what Windows shows.
//
// Skipped, as Win32-only (it lives in the WI struct): "Don't
// Automatically Redraw Screen" (wi.fNoUpdate).

// Graphics Settings, transcribed from dlgGraphics. The largest of them:
// six font lists, six glyph variant radio groups on their own "drg" run,
// and two checkboxes that are bits of one value rather than flags.

void ShowGraphicsSettingsDialogQt()
{
  CONST RCFLAG rgflag[] = {
    {"dxGr_XQ", -1, &gs.fKeepSquare, fFalse},
    {"dxGr_XQ",  0, &gs.fAutoScale,  fFalse},
    {"dxGr_XP",  0, &gs.fSouth,      fFalse},
    {"dxGr_XW",  0, &gs.fMollweide,  fFalse},
    {"dxGr_XN", -1, &gs.fAnimMap,    fFalse} };
  // Each glyph choice is a run on the "drg" numbering: Capricorn and
  // Uranus have two variants, Pluto three, then Lilith, Vertex and Eris
  // two each. The stored value is one based.
  struct { int nFirst, cRadio; int *pn; } rgglyph[] = {
    { 1, 2, &gs.nGlyphCap}, { 3, 2, &gs.nGlyphUra},
    { 5, 3, &gs.nGlyphPlu}, { 8, 2, &gs.nGlyphLil},
    {10, 2, &gs.nGlyphVer}, {12, 2, &gs.nGlyphEri} };
  CONST int cglyph = (int)(sizeof(rgglyph)/sizeof(rgglyph[0]));
  int *rgpnFont[cFontEntry] = {&gs.nFontTxt, &gs.nFontSig, &gs.nFontHou,
    &gs.nFontObj, &gs.nFontAsp, &gs.nFontNak};
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QComboBox *rgpcbFont[cFontEntry];
  char sz[cchSzMax];
  int i, j;

  dlg.setWindowTitle(szTitleGraphics);
  RcBuildDialogQt(&dlg, rgctlGraphics, cctlGraphics, dxGraphics, dyGraphics,
    &rgbuilt);
  RcLoadFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));

  // Windows' "do not automatically update screen".
  QCheckBox *pcbNoUpd = (QCheckBox *)PwRcFindQt(rgbuilt, "dxGr_Wn");
  if (pcbNoUpd != NULL)
    pcbNoUpd->setChecked(FNoUpdateQt());

  // gs.nAllStar is a pair of bits, not two flags.
  QCheckBox *pcbStar1 = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxGr_XU", 1);
  QCheckBox *pcbStar2 = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxGr_XU", 2);
  if (pcbStar1 != NULL)
    pcbStar1->setChecked(FOdd(gs.nAllStar));
  if (pcbStar2 != NULL)
    pcbStar2->setChecked((gs.nAllStar & 2) != 0);

  QLineEdit *peX = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_Xw_x");
  QLineEdit *peY = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_Xw_y");
  QLineEdit *peGrid = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_YXg");
  QLineEdit *peSpace = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_YXj");
  QLineEdit *peTrack = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_XZ");
  QLineEdit *peAU = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_YXS");
  QLineEdit *peRot = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_XW");
  QLineEdit *peTilt = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_XG");
  QLineEdit *peDelay = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_WN");
  QLineEdit *peLeft = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deGr_X", 1);
  QLineEdit *peDeca = (QLineEdit *)PwRcFindQt(rgbuilt, "deGr_YXv");
  if (peX != NULL)     peX->setText(QString::number(gs.xWin));
  if (peY != NULL)     peY->setText(QString::number(gs.yWin));
  if (peGrid != NULL)  peGrid->setText(QString::number(gs.nGridCell));
  if (peSpace != NULL) peSpace->setText(QString::number(gs.cspace));
  if (peTrack != NULL) peTrack->setText(StrSzQt(SzObjNameQt(gs.objTrack)));
  if (peAU != NULL)    peAU->setText(SzFormatRQt(gs.rspace, -6));
  if (peRot != NULL)   peRot->setText(SzFormatRQt(gs.rRot, -3));
  if (peTilt != NULL)  peTilt->setText(SzFormatRQt(gs.rTilt, -3));
  if (peDelay != NULL) peDelay->setText(QString::number(NAnimDelayQt()));
  if (peLeft != NULL)  peLeft->setText(StrSzQt(SzObjNameQt(
    gs.objLeft == 0 ? oSun : NAbs(gs.objLeft)-1)));
  if (peDeca != NULL)  peDeca->setText(QString::number(gs.nDecaSize));

  QComboBox *pcbScale = (QComboBox *)PwRcFindQt(rgbuilt, "dcGr_Xs");
  QComboBox *pcbScaleT = (QComboBox *)PwRcFindQt(rgbuilt, "dcGr_XSS");
  QComboBox *pcbCorner = (QComboBox *)PwRcFindQt(rgbuilt, "dcGr_YXv");
  QComboBox *pcbFill = (QComboBox *)PwRcFindQt(rgbuilt, "dcGr_Xv");
  QComboBox *pcbCity = (QComboBox *)PwRcFindQt(rgbuilt, "dcGr_XL");
  if (pcbScale != NULL) {
    pcbScale->setEditable(fTrue);
    for (i = 100; i <= MAXSCALE; i += 100)
      pcbScale->addItem(QString::number(i));
    pcbScale->setEditText(QString::number(gs.nScale));
  }
  if (pcbScaleT != NULL) {
    pcbScaleT->setEditable(fTrue);
    for (i = 100; i <= MAXSCALE; i += 50)
      pcbScaleT->addItem(QString::number(i));
    pcbScaleT->setEditText(QString::number(gs.nScaleText));
  }
  // Each of these three shows a setting by using it as an INDEX into a
  // name table, and each is bounded here first. The switches that write
  // them validate ("-YXv" against FValidDecaType, "-Xv" against
  // FValidDecaFill, "-XL[1-5]" by construction) and so does the store
  // side below, so nothing a user can do reaches an out of range value
  // today -- but an unbounded index is undefined behaviour whether or not
  // anything reaches it, and UndefinedBehaviorSanitizer reports all three
  // on every run of the suite, because the group that tests them poisons
  // the setting to -1 first exactly as this project's discipline says to.
  // Measured with the settings at -1: the fill combo displayed
  // "Tertiary1", which is rgszProgQt[3] -- a string from the Progressions
  // dialog's rate list, read from before the start of the array. The
  // other two displayed nothing, because what they read was NULL.
  //
  // Windows has the identical unguarded read (wdialog.cpp:2949, 2953 and
  // 2974); this is upstream's shape, corrected on the side that can be
  // tested here.
  if (pcbCorner != NULL) {
    pcbCorner->setEditable(fTrue);
    // Windows lists these in its own order, not array order.
    for (i = 0; i < 7; i++)
      pcbCorner->addItem(rgszWheelCornerQt[rgiWheelCornerOrderQt[i]]);
    pcbCorner->setEditText(rgszWheelCornerQt[
      FValidDecaType(gs.nDecaType) ? gs.nDecaType : 0]);
  }
  if (pcbFill != NULL) {
    pcbFill->setEditable(fTrue);
    for (i = 0; i < 8; i++)
      pcbFill->addItem(rgszDecaFillQt[i]);
    pcbFill->setEditText(rgszDecaFillQt[
      FValidDecaFill(gs.nDecaFill) ? gs.nDecaFill : 0]);
  }
  if (pcbCity != NULL) {
    // No FValid macro for this one: "-XL[1-5]" can only set 1 to 5, and 0
    // is "None", so the range is the length of the table.
    int nCity = gs.fLabelAsp ? gs.nLabelCity : 0;
    pcbCity->setEditable(fTrue);
    for (i = 0; i < 6; i++)
      pcbCity->addItem(rgszCityColorQt[i]);
    pcbCity->setEditText(rgszCityColorQt[FBetween(nCity, 0, 5) ? nCity : 0]);
  }
  for (i = 0; i < cFontEntry; i++) {
    rgpcbFont[i] = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dcGr_Xf", i);
    if (rgpcbFont[i] == NULL)
      continue;
    rgpcbFont[i]->setEditable(fTrue);
    // Only the fonts this slot can actually draw with. rgszFontAllow[]
    // says which, FValidFont() is the test the rest of the program uses,
    // and Windows filters the same way (wdialog.cpp:2956) -- the text
    // slot allows 5 of the 14, not all of them. Offering the other 9 in
    // it meant picking one, watching the chart draw with a font that has
    // no glyphs for it, and then finding the choice silently gone after
    // a save and reload, because "-YXf" zeroes a font a slot does not
    // allow (switch.cpp:1438).
    for (j = 0; j < cFont; j++)
      if (FValidFont(i, j))
        rgpcbFont[i]->addItem(rgszFontDispQt[j]);
    rgpcbFont[i]->setEditText(rgszFontDispQt[
      FBetween(*rgpnFont[i], 0, cFont-1) ? *rgpnFont[i] : 0]);
  }

  RcLoadRadioQt(rgbuilt, 1, 3,
    gs.objLeft > 0 ? 1 : (gs.objLeft < 0 ? 2 : 0));
  for (i = 0; i < cglyph; i++)
    RcLoadRadioSzQt(rgbuilt, "drg", rgglyph[i].nFirst, rgglyph[i].cRadio,
      *rgglyph[i].pn - 1);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindQt(rgbuilt, "deGr_Xw_x"));
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  int nx = peX != NULL ? NFieldQt(peX->text()) : gs.xWin;
  int ny = peY != NULL ? NFieldQt(peY->text()) : gs.yWin;
  if (!FValidGraphX(nx)) { ErrorEnsureQt(&dlg, nx, "horizontal size"); goto LAgain; }
  if (!FValidGraphY(ny)) { ErrorEnsureQt(&dlg, ny, "vertical size"); goto LAgain; }

  // The other numeric fields, checked the same way and BEFORE anything is
  // stored, so a bad one refuses the dialog instead of half-applying it.
  // QString::toInt() answers 0 for an empty or non-numeric field, so a
  // bad value is one keystroke away.
  //
  // The delay is the one that bites: SetAnimDelayQt(0) is
  // QTimer::setInterval(0), which fires as fast as the event loop will
  // let it, for as long as the program runs. -WN has refused 0 since
  // forever (FValidTimer is 1..32000); this dialog accepted it.
  //
  // The grid cell count is the one that matters most quietly: it bounds
  // loops that index object arrays in the grid chart, so a value past
  // cObj is an out-of-range read rather than a strange picture.
  int nDelay = peDelay != NULL ? NFieldQt(peDelay->text()) : NAnimDelayQt();
  int nGrid = peGrid != NULL ? NFieldQt(peGrid->text()) : gs.nGridCell;
  int nDeca = peDeca != NULL ? NFieldQt(peDeca->text()) : gs.nDecaSize;
  real rRotN = peRot != NULL ? RFieldQt(peRot->text()) : gs.rRot;
  real rTiltN = peTilt != NULL ? RFieldQt(peTilt->text()) : gs.rTilt;
  if (!FValidTimer(nDelay))
    { ErrorEnsureQt(&dlg, nDelay, "animation delay"); goto LAgain; }
  if (!FValidGrid(nGrid))
    { ErrorEnsureQt(&dlg, nGrid, "grid cell count"); goto LAgain; }
  if (!FValidDecaSize(nDeca))
    { ErrorEnsureQt(&dlg, nDeca, "wheel corner size"); goto LAgain; }
  if (!FValidRotation(rRotN))
    { ErrorEnsureRQt(&dlg, rRotN, "horizon rotation"); goto LAgain; }
  if (!FValidTilt(rTiltN))
    { ErrorEnsureRQt(&dlg, rTiltN, "horizon tilt"); goto LAgain; }

  // Five more fields Windows checks here (wdialog.cpp:2993-3002) that this
  // dialog stored unchecked. Two of them are memory safety rather than a
  // strange picture: gs.objTrack and gs.objLeft are used to INDEX
  // planet[] (xcharts1.cpp:1680, 2321, 3113), and both come from
  // NParseSz(), which hands back whatever number was typed. "9999" in the
  // telescope planet box was an out-of-range read of an object array.
  //
  // Every combo box here is editable, so none of these is a menu of safe
  // choices: toInt() answers 0 for anything it cannot parse, and 0 is
  // outside all three integer ranges.
  int nScaleN = pcbScale != NULL ?
    NFieldQt(pcbScale->currentText()) : gs.nScale;
  int nScaleTN = pcbScaleT != NULL ?
    NFieldQt(pcbScaleT->currentText()) : gs.nScaleText;
  real rSpaceN = peAU != NULL ? RFieldQt(peAU->text()) : gs.rspace;
  int nTrack = gs.objTrack, nLeft = 0;

  if (peTrack != NULL) {
    SzFieldQt(sz, peTrack->text());
    nTrack = FMatchSz(sz, "None") ? -1 : NParseSz(sz, pmObject);
  }
  if (peLeft != NULL) {
    SzFieldQt(sz, peLeft->text());
    nLeft = NParseSz(sz, pmObject);
  }
  if (!FValidScale(nScaleN))
    { ErrorEnsureQt(&dlg, nScaleN, "character scale"); goto LAgain; }
  if (!FValidScaleText(nScaleTN))
    { ErrorEnsureQt(&dlg, nScaleTN, "text scale"); goto LAgain; }
  if (!FValidTelescope(nTrack))
    { ErrorEnsureQt(&dlg, nTrack, "telescope planet"); goto LAgain; }
  if (!FValidZoom(rSpaceN))
    { ErrorEnsureRQt(&dlg, rSpaceN, "telescope zoom"); goto LAgain; }
  if (peLeft != NULL && !FItem(nLeft))
    { ErrorEnsureQt(&dlg, nLeft, "rotation planet"); goto LAgain; }

  RcStoreFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));
  if (pcbNoUpd != NULL)
    SetNoUpdateQt(pcbNoUpd->isChecked());
  gs.nAllStar = (pcbStar1 != NULL && pcbStar1->isChecked()) |
    ((pcbStar2 != NULL && pcbStar2->isChecked()) << 1);
  flag fResize = (gs.xWin != nx || gs.yWin != ny);
  gs.xWin = nx; gs.yWin = ny;
  gs.nGridCell = nGrid;
  // gi.rgspace is allocated once, as oNorm1*gs.cspace entries, and every
  // allocation site guards on it being NULL (xdevice.cpp:2608,
  // xcharts1.cpp:2810) -- so a CHANGED count has to free it or the next
  // render walks a bigger ring than the buffer holds. xcharts1.cpp:2693
  // writes at gi.ispace*oNorm1 with gi.ispace cycling modulo the NEW
  // gs.cspace, which is a heap overflow, not a wrong picture. Windows
  // frees it here (wdialog.cpp:3014) and so does the "-YXj" switch
  // handler; this assigned the field and nothing else.
  if (peSpace != NULL) {
    int cspaceNew = NFieldQt(peSpace->text());

    if (gs.cspace != cspaceNew) {
      gs.cspace = cspaceNew;
      if (gi.rgspace != NULL) {
        DeallocateP(gi.rgspace);
        gi.rgspace = NULL;
      }
    }
  }
  gs.rspace = rSpaceN;
  gs.rRot = rRotN;
  gs.rTilt = rTiltN;
  gs.nDecaSize = nDeca;
  SetAnimDelayQt(nDelay);
  gs.objTrack = nTrack;
  gs.nScale = nScaleN;
  gs.nScaleText = nScaleTN;
  // FEqSzI() and break on the FIRST match, which is what Windows does for
  // all three of these (wdialog.cpp:3038, 3044, 3080), rather than
  // FMatchSz() keeping the LAST.
  //
  // FMatchSz() matches a prefix of three characters or more, and two of
  // these lists contain entries that are prefixes of other entries -- so
  // picking a row from the dropdown could store a DIFFERENT row:
  // "Region" also matched "Region+State", and "Rays 1" matched both
  // "Rays 1,2" and "Rays 12345", with the last one winning. Same shape as
  // the font list's "Astro" selecting Astronomicon, and reachable by
  // clicking rather than typing.
  //
  // The two integer settings fall back to 0 when nothing matches, again
  // as Windows does. The city colour pair does not: Windows leaves both
  // fields alone in that case (i lands on 6 and neither branch runs), and
  // so does this.
  if (pcbCorner != NULL) {
    SzFieldQt(sz, pcbCorner->currentText());
    for (i = 0; i < 7; i++)
      if (FEqSzI(sz, rgszWheelCornerQt[i]))
        break;
    gs.nDecaType = i < 7 ? i : 0;
  }
  if (pcbFill != NULL) {
    SzFieldQt(sz, pcbFill->currentText());
    for (i = 0; i < 8; i++)
      if (FEqSzI(sz, rgszDecaFillQt[i]))
        break;
    gs.nDecaFill = i < 8 ? i : 0;
  }
  if (pcbCity != NULL) {
    SzFieldQt(sz, pcbCity->currentText());
    for (i = 0; i < 6; i++)
      if (FEqSzI(sz, rgszCityColorQt[i]))
        break;
    if (i <= 0)
      gs.fLabelAsp = fFalse;
    else if (i < 6) {
      gs.fLabelAsp = fTrue;
      gs.nLabelCity = i;
    }
  }
  for (i = 0; i < cFontEntry; i++) {
    if (rgpcbFont[i] == NULL)
      continue;
    SzFieldQt(sz, rgpcbFont[i]->currentText());
    // Windows' loop, order and all (wdialog.cpp:3050). Three things it
    // does that a plain 0..cFont-1 scan does not:
    //
    // The ORDER is rgnFontOrderQt[] below -- "Astro" is checked before
    // "Astrolog" and "Astronomicon" because FMatchSz() takes a prefix of
    // three characters or more, so all three match the typed word "Astro"
    // and only the exact one should win. This took the LAST match instead
    // of the first, so "Astro" selected Astronomicon.
    //
    // It skips fonts this slot does not allow, which the list above no
    // longer offers but an editable combo can still be typed into.
    //
    // And no match at all falls back to Astrolog's own font rather than
    // leaving whatever was there, which is what makes a typo visible.
    for (j = 0; j < cFont; j++)
      if (FValidFont(i, rgnFontOrderQt[j]) &&
        FMatchSz(sz, rgszFontDispQt[rgnFontOrderQt[j]]))
        break;
    *rgpnFont[i] = j < cFont ? rgnFontOrderQt[j] : 0;
  }
  // gs.nFontAll is the six fields above PACKED, and it is not a cache:
  // "Save Program Settings" writes it as ":YXf #%06x" (io.cpp:2572), the
  // metafile writer sizes its object table from it (xdevice.cpp:1808 and
  // 1866) and File Settings' "Use Astrolog Font" box reads it. Storing
  // the six without recomputing it meant a font chosen here was SAVED
  // WRONG and could put a metafile's declared object count out of step
  // with the fonts the drawing then selected.
  //
  // gi.nFontPrev with it: that is what File Settings multiplies by when
  // the box is ticked again (qtdialog.cpp, "gs.nFontAll = checked *
  // gi.nFontPrev"), so without this, unticking and re-ticking restored
  // whatever astrolog.as had rather than what the user just picked.
  // Windows does both, in this order, at wdialog.cpp:3067; so does the
  // "-YXf" switch handler (switch.cpp:1446).
  gs.nFontAll = gs.nFontTxt*0x100000 + gs.nFontSig*0x10000 +
    gs.nFontHou*0x1000 + gs.nFontObj*0x100 + gs.nFontAsp*0x10 +
    gs.nFontNak;
  if (gs.nFontAll != 0)
    gi.nFontPrev = gs.nFontAll;
  i = NRcStoreRadioQt(rgbuilt, 1, 3, 0);
  if (peLeft != NULL)
    gs.objLeft = (i == 0 ? 0 : (i == 1 ? nLeft+1 : -nLeft-1));
  for (i = 0; i < cglyph; i++)
    *rgglyph[i].pn = NRcStoreRadioSzQt(rgbuilt, "drg", rgglyph[i].nFirst,
      rgglyph[i].cRadio, *rgglyph[i].pn - 1) + 1;
  // ResizeWindowToChartQt(), not a bare resize() of the window to the
  // chart's size: the window is bigger than its chart viewport by the
  // menu bar and the frame, and with "Window Resizes Chart" on (the
  // default) the viewport's size is then written straight back into
  // gs.xWin/gs.yWin by the canvas -- so typing 800 by 600 here produced
  // a chart of 800 by rather less than 600, silently, and reopening the
  // dialog showed the reduced number. That function measures the chrome
  // and adds it, which is what it exists for.
  //
  // Guarded on the flag, as Windows guards it on wi.fWindowChart
  // (wdialog.cpp:3006): with the chart keeping its own size there is
  // nothing to correct, and the canvas is resized to match it by
  // RedrawQt() instead.
  if (fResize && FWindowChartQt())
    ResizeWindowToChartQt();
  // OK here shows the graphics chart, as Windows' DlgGraphics ends with
  // "us.fGraphics = wi.fRedraw = wi.fMenuAll = fTrue": changing a
  // graphics setting while looking at a text chart otherwise appears to
  // have done nothing at all.
  us.fGraphics = fTrue;
  RedoMenuQt();
  RecastAndRedrawQt();
}


// Chart info entry, equivalent to Windows' DlgInfo. This is the dialog that
// lets someone actually create a chart interactively instead of only ever
// loading one from disk.

// The four atlas buttons Windows' chart info dialogs carry, wired to the
// lookups in atlas.cpp. Those fill a Win32 listbox directly; the Qt build
// receives their rows through pfnAtlasRow instead (see atlas.cpp), which
// is set only while one of these runs.

#ifdef ATLAS
static QListWidget *s_plistAtlasQt = NULL;
static QVector<int> s_rgiaeQt;

static void AtlasRowQt(CONST char *sz, int iae)
{
  if (s_plistAtlasQt == NULL)
    return;
  // StrSzQt(), not the implicit UTF-8: these rows carry Astrolog's degree
  // sign as a single high byte, which decoded as UTF-8 is invalid and comes
  // out as a replacement character -- and not fromLatin1() either, which
  // this was, because under "-Ya3" the city names are UTF-8.
  s_plistAtlasQt->addItem(StrSzQt(sz));
  s_rgiaeQt.append(iae);
}

// Run one lookup with the rows going to "plist".
static void RcAtlasRunQt(QListWidget *plist, int nWhich, QLineEdit *peLoc,
  QComboBox *pcbLon, QComboBox *pcbLat, CI *pci, int ilist = 12)
{
  char sz[cchSzMax];
  int i;
  real lon, lat;

  if (plist == NULL)
    return;
  plist->clear();
  s_plistAtlasQt = plist;
  s_rgiaeQt.clear();
  pfnAtlasRow = AtlasRowQt;

  if (nWhich == 0) {                     // Lookup City
    SzFieldQt(sz, peLoc->text());
    if (!DisplayAtlasLookup(sz, 1, &ilist))
      plist->addItem("Couldn't get atlas data!");
  } else if (nWhich == 1) {              // Nearby Cities
    lon = RParseSz(BaStrQt(pcbLon->currentText()).constData(), pmLon);
    lat = RParseSz(BaStrQt(pcbLat->currentText()).constData(), pmLat);
    if (!DisplayAtlasNearby(lon, lat, 1, &ilist, fFalse))
      plist->addItem("Couldn't get atlas data!");
  } else {                               // Time Changes
    SzFieldQt(sz, peLoc->text());
    pfnAtlasRow = NULL;
    if (!DisplayAtlasLookup(sz, 0, &i)) {
      pfnAtlasRow = NULL;
      s_plistAtlasQt = NULL;
      plist->addItem("Put a valid city in the Location field first.");
      return;
    }
    pfnAtlasRow = AtlasRowQt;
    if (!DisplayTimezoneChanges(is.rgae[i].izn, 1, pci))
      plist->addItem("Couldn't get time zone data!");
  }
  pfnAtlasRow = NULL;
  s_plistAtlasQt = NULL;
}

// "Apply Info": copy the selected atlas row -- or, failing that, the city
// already typed in the Location field -- into the location, zone and
// Daylight fields, and put the atlas's own spelling of the city back into
// Location. Windows' dbInAppl, wdialog.cpp:324.
//
// Two of those were WRONG ANSWERS rather than missing conveniences. The
// zone came from ZondefFromIzn(), which is the zone area's LATEST offset
// -- today's, with no history in it -- and Daylight Saving was never
// touched at all. Windows asks DisplayTimezoneChanges(izn, fFalse, &ci),
// which walks that zone's change table for the chart's own date and fills
// in BOTH. So a summer birthday in a daylight zone was cast an hour out,
// and any date before the last zone change got the modern offset, both
// silently and both from the button whose whole purpose is to get this
// right.
//
// The date it asks about comes from the DIALOG, not from the last cast
// chart, since that is what the user is in the middle of typing. The
// Defaults dialog has no date fields, which is exactly what Windows'
// "fDefault" skips -- and it is why this takes rgbuilt and looks its own
// controls up: the two dialogs spell them "dcIn*" and "dcDe*".

static void RcAtlasApplyQt(QListWidget *plist,
  CONST QVector<RCBUILT> &rgbuilt, flag fDefault)
{
  char sz[cchSzMax];
  CI ci;
  int iRow, iae = -1, nSav;

  if (plist == NULL)
    return;
  QLineEdit *peLoc = (QLineEdit *)PwRcFindQt(rgbuilt,
    fDefault ? "deDeLoc" : "deInLoc");
  iRow = NListSelRowQt(plist);
  if (iRow >= 0 && iRow < s_rgiaeQt.size())
    iae = s_rgiaeQt[iRow];
  if (iae < 0) {
    // Nothing usable picked from the list: fall back to the Location
    // field, so the button also works for a city typed rather than
    // chosen. That fallback was missing too.
    if (peLoc == NULL)
      return;
    SzFieldQt(sz, peLoc->text());
    if (!DisplayAtlasLookup(sz, 0, &iae)) {
      PrintWarning("Please have a valid city selected in 'Atlas Lookups', "
        "or a valid city already in the 'Location' field.");
      return;
    }
  }

  ci = ciMain;
  if (!fDefault) {
    QComboBox *pcbT;
    if ((pcbT = (QComboBox *)PwRcFindQt(rgbuilt, "dcInMon")) != NULL)
      ci.mon = NParseSz(BaStrQt(pcbT->currentText()).constData(), pmMon);
    if ((pcbT = (QComboBox *)PwRcFindQt(rgbuilt, "dcInDay")) != NULL)
      ci.day = NParseSz(BaStrQt(pcbT->currentText()).constData(), pmDay);
    if ((pcbT = (QComboBox *)PwRcFindQt(rgbuilt, "dcInYea")) != NULL)
      ci.yea = NParseSz(BaStrQt(pcbT->currentText()).constData(), pmYea);
    if ((pcbT = (QComboBox *)PwRcFindQt(rgbuilt, "dcInTim")) != NULL)
      ci.tim = RParseSz(BaStrQt(pcbT->currentText()).constData(), pmTim);
  }
  if (!DisplayTimezoneChanges(is.rgae[iae].izn, 0, &ci))
    PrintWarning("Couldn't get time zone data!");

  QComboBox *pcbDst = (QComboBox *)PwRcFindQt(rgbuilt,
    fDefault ? "dcDeDst" : "dcInDst");
  QComboBox *pcbZon = (QComboBox *)PwRcFindQt(rgbuilt,
    fDefault ? "dcDeZon" : "dcInZon");
  QComboBox *pcbLon = (QComboBox *)PwRcFindQt(rgbuilt,
    fDefault ? "dcDeLon" : "dcInLon");
  QComboBox *pcbLat = (QComboBox *)PwRcFindQt(rgbuilt,
    fDefault ? "dcDeLat" : "dcInLat");

  // The same formatting SetEditSZOA() uses on Windows, and the same
  // RcLoadChartInfoQt() puts in these fields when the dialog opens.
  if (pcbDst != NULL) {
    pcbDst->setEditText(SzDstEditQt(ci.dst));
  }
  if (pcbZon != NULL)
    pcbZon->setEditText(SzZoneEditQt(ci.zon));
  nSav = us.fAnsiChar; us.fAnsiChar = fFalse;
  sprintf2(S(sz), "%s", SzLocation(is.rgae[iae].lon, is.rgae[iae].lat));
  us.fAnsiChar = nSav;
  sz[is.ichLocSplit] = chNull;
  if (pcbLon != NULL) pcbLon->setEditText(SzCoordEditQt(&sz[0]));
  if (pcbLat != NULL) pcbLat->setEditText(SzCoordEditQt(&sz[is.ichLocSplit+1]));
  if (peLoc != NULL) peLoc->setText(StrSzQt(SzCity(iae)));
}
#endif // ATLAS


// Chart info, transcribed from dlgInfo: the date, time and place fields,
// Windows' Now and Recall buttons, and the four atlas lookups with their
// results list. The same dialog serves chart #2 with a different title,
// as it does on Windows.

static void RcLoadChartInfoQt(CONST QVector<RCBUILT> &rgbuilt, CONST CI *pci)
{
  char sz[cchSzMax];
  int nSavChar;

  sprintf2(S(sz), "%.3s", szMonth[FValidMon(pci->mon) ? pci->mon : 1]);
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInMon"), sz,
    RgstrMonthQt());
  // A day the month does not have is shown as 1, as Windows'
  // SetEditMDYT() shows it, rather than as a number OK will refuse.
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInDay"),
    QString::number(FValidDay(pci->day, FValidMon(pci->mon) ? pci->mon : 1,
    pci->yea) ? pci->day : 1), RgstrDayQt());
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInYea"),
    QString::number(pci->yea), RgstrYearQt());
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInTim"),
    StrTimEditQt(pci->tim), RgstrTimeQt());
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInDst"),
    SzDstEditQt(pci->dst), RgstrDstQt());
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInZon"),
    SzZoneEditQt(pci->zon), RgstrZoneQt());
  // SzLocation()'s degree byte confuses the parse back, so ask for it
  // without, the way Windows' SetEditSZOA does.
  nSavChar = us.fAnsiChar; us.fAnsiChar = fFalse;
  sprintf2(S(sz), "%s", SzLocation(pci->lon, pci->lat));
  us.fAnsiChar = nSavChar;
  sz[is.ichLocSplit] = chNull;
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInLon"),
    SzCoordEditQt(&sz[0]), RgstrLonQt());
  FillComboQt((QComboBox *)PwRcFindQt(rgbuilt, "dcInLat"),
    SzCoordEditQt(&sz[is.ichLocSplit+1]), RgstrLatQt());
  QLineEdit *peName = (QLineEdit *)PwRcFindQt(rgbuilt, "deInNam");
  QLineEdit *peLoc = (QLineEdit *)PwRcFindQt(rgbuilt, "deInLoc");
  if (peName != NULL)
    peName->setText(StrSzQt(FSzSet(pci->nam) ? pci->nam : ""));
  if (peLoc != NULL)
    peLoc->setText(StrSzQt(FSzSet(pci->loc) ? pci->loc : ""));
}


// "Now" and "Recall" refill the date, time and place fields and leave the
// name and location boxes exactly as they stand, typed text included:
// Windows' two buttons jump to a label below the lines that set those two
// controls. Reloading everything put back the name the dialog opened with
// over whatever the user had just typed.
static void RcReloadChartInfoQt(CONST QVector<RCBUILT> &rgbuilt,
  CONST CI *pci)
{
  QLineEdit *peName = (QLineEdit *)PwRcFindQt(rgbuilt, "deInNam");
  QLineEdit *peLoc = (QLineEdit *)PwRcFindQt(rgbuilt, "deInLoc");
  QString strName = peName != NULL ? peName->text() : QString();
  QString strLoc = peLoc != NULL ? peLoc->text() : QString();

  RcLoadChartInfoQt(rgbuilt, pci);
  if (peName != NULL)
    peName->setText(strName);
  if (peLoc != NULL)
    peLoc->setText(strLoc);
}


static void ShowChartInfoForQt(CI *pci, CONST char *szTitle)
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  CI ci = *pci;

  dlg.setWindowTitle(szTitle);
  RcBuildDialogQt(&dlg, rgctlInfo, cctlInfo, dxInfo, dyInfo, &rgbuilt);
  RcLoadChartInfoQt(rgbuilt, pci);

  QComboBox *pcbLon = (QComboBox *)PwRcFindQt(rgbuilt, "dcInLon");
  QComboBox *pcbLat = (QComboBox *)PwRcFindQt(rgbuilt, "dcInLat");
  QComboBox *pcbZon = (QComboBox *)PwRcFindQt(rgbuilt, "dcInZon");
  QLineEdit *peLoc = (QLineEdit *)PwRcFindQt(rgbuilt, "deInLoc");
  QListWidget *plist = (QListWidget *)PwRcFindQt(rgbuilt, "dlIn");

  // Now: today's date and time at the default location. Recall: whatever
  // was last saved. Both refill the fields rather than closing.
  QPushButton *ppbNow = (QPushButton *)PwRcFindQt(rgbuilt, "dbInNow");
  QPushButton *ppbSet = (QPushButton *)PwRcFindQt(rgbuilt, "dbInSet");
  if (ppbNow != NULL)
    QObject::connect(ppbNow, &QPushButton::clicked, &dlg, [&rgbuilt, &ci]() {
      CI ciT;
#ifdef TIMEFUNC
      GetTimeNow(&ciT.mon, &ciT.day, &ciT.yea, &ciT.tim, ciDefa.dst,
        ciDefa.zon);
      ciT.dst = ciDefa.dst; ciT.zon = ciDefa.zon;
      ciT.lon = ciDefa.lon; ciT.lat = ciDefa.lat;
      // The NAME and LOCATION stay the chart's, and are the two fields
      // Windows deliberately leaves alone here: dbInNow assigns date,
      // time, zone, daylight and coordinates into its working copy and
      // nothing else (wdialog.cpp:1206), so the strings survive. This
      // took them from ciDefa instead, which for most users is empty --
      // so typing a name and pressing "Now" erased it.
      ciT.nam = ci.nam; ciT.loc = ci.loc;
      RcReloadChartInfoQt(rgbuilt, &ciT);
#endif
    });
  if (ppbSet != NULL)
    QObject::connect(ppbSet, &QPushButton::clicked, &dlg, [&rgbuilt]() {
      RcReloadChartInfoQt(rgbuilt, &ciSave);
    });

#ifdef ATLAS
  QPushButton *ppbCity = (QPushButton *)PwRcFindQt(rgbuilt, "dbInCity");
  QPushButton *ppbCoor = (QPushButton *)PwRcFindQt(rgbuilt, "dbInCoor");
  QPushButton *ppbChan = (QPushButton *)PwRcFindQt(rgbuilt, "dbInChan");
  QPushButton *ppbAppl = (QPushButton *)PwRcFindQt(rgbuilt, "dbInAppl");
  if (ppbCity != NULL)
    QObject::connect(ppbCity, &QPushButton::clicked, &dlg,
      [plist, peLoc, pcbLon, pcbLat, &ci]() {
        RcAtlasRunQt(plist, 0, peLoc, pcbLon, pcbLat, &ci, 14); });
  if (ppbCoor != NULL)
    QObject::connect(ppbCoor, &QPushButton::clicked, &dlg,
      [plist, peLoc, pcbLon, pcbLat, &ci]() {
        RcAtlasRunQt(plist, 1, peLoc, pcbLon, pcbLat, &ci, 14); });
  if (ppbChan != NULL)
    QObject::connect(ppbChan, &QPushButton::clicked, &dlg,
      [plist, peLoc, pcbLon, pcbLat, &ci, &rgbuilt]() {
        // Windows takes the year from the dialog for this one.
        QComboBox *pcbYea = (QComboBox *)PwRcFindQt(rgbuilt, "dcInYea");
        if (pcbYea != NULL)
          ci.yea = NParseSz(BaStrQt(pcbYea->currentText()).constData(),
            pmYea);
        RcAtlasRunQt(plist, 2, peLoc, pcbLon, pcbLat, &ci, 14); });
  if (ppbAppl != NULL)
    QObject::connect(ppbAppl, &QPushButton::clicked, &dlg,
      [plist, &rgbuilt]() {
        RcAtlasApplyQt(plist, rgbuilt, fFalse); });
#endif

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindQt(rgbuilt, "dcInMon"));
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  QByteArray ba;
  QComboBox *pcb;
  ci = *pci;
  if ((pcb = (QComboBox *)PwRcFindQt(rgbuilt, "dcInMon")) != NULL) {
    ba = BaStrQt(pcb->currentText());
    ci.mon = NParseSz(ba.constData(), pmMon); }
  if ((pcb = (QComboBox *)PwRcFindQt(rgbuilt, "dcInDay")) != NULL) {
    ba = BaStrQt(pcb->currentText());
    ci.day = NParseSz(ba.constData(), pmDay); }
  if ((pcb = (QComboBox *)PwRcFindQt(rgbuilt, "dcInYea")) != NULL) {
    ba = BaStrQt(pcb->currentText());
    ci.yea = NParseSz(ba.constData(), pmYea); }
  if ((pcb = (QComboBox *)PwRcFindQt(rgbuilt, "dcInTim")) != NULL) {
    ba = BaStrQt(pcb->currentText());
    ci.tim = RParseSz(ba.constData(), pmTim); }
  if ((pcb = (QComboBox *)PwRcFindQt(rgbuilt, "dcInDst")) != NULL) {
    ba = BaStrQt(pcb->currentText());
    ci.dst = RParseSz(ba.constData(), pmDst); }
  if (pcbZon != NULL) { ba = BaStrQt(pcbZon->currentText());
    ci.zon = RParseSz(ba.constData(), pmZon); }
  if (pcbLon != NULL) { ba = BaStrQt(pcbLon->currentText());
    ci.lon = RParseSz(ba.constData(), pmLon); }
  if (pcbLat != NULL) { ba = BaStrQt(pcbLat->currentText());
    ci.lat = RParseSz(ba.constData(), pmLat); }

  // Each field named, and the dialog left up, as Windows' DlgInfo does
  // with eight EnsureN() lines. This said "One or more chart info fields
  // are invalid" about a dialog it had already closed.
  if (!FValidMon(ci.mon))
    { ErrorEnsureQt(&dlg, ci.mon, "month"); goto LAgain; }
  if (!FValidYea(ci.yea))
    { ErrorEnsureQt(&dlg, ci.yea, "year"); goto LAgain; }
  if (!FValidDay(ci.day, ci.mon, ci.yea))
    { ErrorEnsureQt(&dlg, ci.day, "day"); goto LAgain; }
  if (!FValidTim(ci.tim))
    { ErrorEnsureRQt(&dlg, ci.tim, "time"); goto LAgain; }
  if (!FValidDst(ci.dst))
    { ErrorEnsureRQt(&dlg, ci.dst, "daylight saving"); goto LAgain; }
  if (!FValidZon(ci.zon))
    { ErrorEnsureRQt(&dlg, ci.zon, "time zone"); goto LAgain; }
  if (!FValidLon(ci.lon))
    { ErrorEnsureRQt(&dlg, ci.lon, "longitude"); goto LAgain; }
  if (!FValidLat(ci.lat))
    { ErrorEnsureRQt(&dlg, ci.lat, "latitude"); goto LAgain; }
  QLineEdit *peName = (QLineEdit *)PwRcFindQt(rgbuilt, "deInNam");
  // SzClone and assign, NOT FCloneSz. A CI's nam and loc are copied
  // around by value all over this program -- ciCore into ciMain, ciTwin
  // and the whole chart ring at startup, into ciSave by Store Chart Info,
  // into every entry of the chart list -- so several CIs share one
  // string, and nothing anywhere frees one. That is what SzClone() is
  // for, and why it deliberately un-counts its own allocation: these are
  // meant to outlive every copy. io.cpp does it this way in eight places
  // and wdialog.cpp, the oracle, in two.
  //
  // FCloneSz FREES the old pointer, so editing a name here pulled it out
  // from under every other CI still holding it -- ciMain's, which is what
  // the chart header prints from.
  if (peName != NULL)
    ci.nam = SzClone(BaStrQt(peName->text()).constData());
  if (peLoc != NULL)
    ci.loc = SzClone(BaStrQt(peLoc->text()).constData());
  *pci = ci;
  // Chart #1 reached through the Charts dialog is ciMain, which every
  // recast overwrites from ciCore: Windows' DlgInfo stores both
  // (wdialog.cpp, "if (wi.nDlgChart == 1) ciCore = ci"), and without the
  // second the edit was simply gone.
  if (pci == &ciMain)
    ciCore = ci;
  // No "ciSave = ci" here. Windows' DlgInfo OK handler (wdialog.cpp:1238)
  // writes rgpci[] and nothing else; ciSave is the Chart menu's Store slot
  // and SetRelQt()'s midpoint stash, and this dialog filling it made the
  // Recall button hand back the last info OK'd rather than the last info
  // stored, and lost the chart a midpoint mode was meant to return to.
  RecastAndRedrawQt();
}

void ShowChartInfoDialogQt()
{
  ShowChartInfoForQt(&ciCore, szTitleInfo);
}

void ShowChartInfo2DialogQt()
{
  ShowChartInfoForQt(&ciTwin, "Set Chart #2 Info");
}


// Load a chart file into one of the six chart slots (rgpci/rgpcp, where
// slot 1 is the main chart and 2-6 are the extra rings a bi/tri/.../hexa
// wheel draws), equivalent to Windows' DlgOpenChart when wi.nDlgChart > 1.
// FInputData() always loads into ciCore, so for the extra slots the
// current chart is saved, the file is read, the result copied into the
// target slot, and ciCore put back -- same dance Windows does.

static flag FOpenChartIntoQt(int iChart, CONST char *szFile)
{
  CI ciT = ciCore;

  if (!FInputData(szFile)) {
    ciCore = ciT;
    return fFalse;
  }
  if (iChart <= 1)
    cp1 = cp0;
  else {
    *rgpci[iChart] = ciCore;
    *rgpcp[iChart] = cp0;
    ciCore = ciT;
  }
  return fTrue;
}

static void ShowOpenChartIntoDialogQt(int iChart)
{
  if (FNoReadQt())
    return;
  QString qsTitle = iChart <= 1 ? QString("Open Chart") :
    QString("Open Chart #%1").arg(iChart);
  // The filter list is Windows' DlgOpenChart lpstrFilter, verbatim: every
  // format FInputData() can read gets its own row there, not just .as.
  QFileDialog dlg(gi.qwind, qsTitle, StrLastDirQt(qsTitle),
    "Astrolog Files (*.as);;"
    "Astrological Exchange Files (*.aaf);;"
    "Quick*Chart Files (*.qck);;"
    "Astrodatabank Files (*.xml);;"
    "iCalendar Files (*.ics);;"
    "Text Files [Solar Fire] (*.txt);;"
    "All Files (*)");
  dlg.setFileMode(QFileDialog::ExistingFile);
  SizeFileDlgQt(&dlg);
  QString qs = dlg.exec() != QDialog::Accepted ||
    dlg.selectedFiles().isEmpty() ? QString() : dlg.selectedFiles()[0];
  if (qs.isEmpty())
    return;
  NoteLastDirQt(qsTitle, qs);
  QByteArray ba = qs.toLocal8Bit();
  if (!FOpenChartIntoQt(iChart, ba.constData())) {
    QMessageBox::warning(gi.qwind, szAppName, "Could not read that chart file.");
    return;
  }
  RecastAndRedrawQt();
}

// File / Open Chart. Slot 1 is not a special case: Windows' DlgOpenChart
// runs the same body for every slot, and the branch it takes for slot 1
// ("cp1 = cp0") is the half this used to skip by having a separate
// function of its own. One path also means one filter list.

void ShowOpenChartDialogQt()
{
  ShowOpenChartIntoDialogQt(1);
}


void ShowOpenChart2DialogQt()
{
  ShowOpenChartIntoDialogQt(2);
}


// The multi-chart manager, equivalent to Windows' DlgInfoAll ("Charts #3
// Through #6" on the Info menu, though it covers all six): a summary line
// per chart slot with buttons to load a file into it or edit its info,
// plus how many of those slots the wheel actually draws and which of them
// are progressed.

// Charts #1 through #6, transcribed from dlgInfoAll. Two lines of summary
// per chart in static text, an Open and a Set Info button for each, the
// relationship type as a radio group, and which charts progress.

static void RcLoadInfoAllQt(CONST QVector<RCBUILT> &rgbuilt)
{
  char sz[cchSzMax];
  int i, n, nSav;
  flag fSav;
  CI *pci;

  // Windows asks for the degree sign here (fAnsiChar 2) since these are
  // display only, and the fields are never parsed back.
  nSav = us.fAnsiChar; us.fAnsiChar = 2;
  fSav = us.fGraphics; us.fGraphics = fTrue;
  for (i = 1; i <= cRing; i++) {
    pci = rgpci[i];
    n = DayOfWeek(pci->mon, pci->day, pci->yea);
    sprintf2(S(sz), "%.3s %s %s (%cT Zone %s) %s", szDay[n],
      SzDate(pci->mon, pci->day, pci->yea, 3), SzTim(pci->tim),
      ChDst(pci->dst), SzZone(pci->zon), SzLocation(pci->lon, pci->lat));
    QLabel *pl = (QLabel *)PwRcFindIdxQt(rgbuilt, "ds", (i-1)*2 + 1);
    if (pl != NULL)
      pl->setText(StrSzQt(sz));
    // SzSet() on both, as RcFillChartListQt() already does and for the
    // same reason: a CI's nam and loc are NULL until something sets them,
    // and ciThre through ciSixt start that way (data.cpp:160). Passing a
    // NULL to "%s" is undefined behaviour, and what glibc does with it is
    // print the word -- measured, the four slot labels read
    // "(null)(null)". Windows has the identical unguarded form
    // (wdialog.cpp:1343); this is the fourth site of that shape found
    // here, after the three chart list filters.
    sprintf2(S(sz), "%s%s%s", SzSet(pci->nam),
      FSzSet(pci->nam) && FSzSet(pci->loc) ? "; " : "", SzSet(pci->loc));
    pl = (QLabel *)PwRcFindIdxQt(rgbuilt, "ds", (i-1)*2 + 2);
    if (pl != NULL)
      pl->setText(StrSzQt(sz));
  }
  us.fAnsiChar = nSav; us.fGraphics = fSav;
}


void ShowChartsAllDialogQt()
{
  QDialog dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  int i;

  dlg.setWindowTitle(szTitleInfoAll);
  RcBuildDialogQt(&dlg, rgctlInfoAll, cctlInfoAll, dxInfoAll, dyInfoAll,
    &rgbuilt);
  RcLoadInfoAllQt(rgbuilt);

  for (i = 1; i <= cRing; i++) {
    QPushButton *ppbOpen =
      (QPushButton *)PwRcFindIdxQt(rgbuilt, "dbIa_o", i);
    QPushButton *ppbInfo =
      (QPushButton *)PwRcFindIdxQt(rgbuilt, "dbIa_i", i);
    if (ppbOpen != NULL)
      QObject::connect(ppbOpen, &QPushButton::clicked, &dlg,
        [i, &rgbuilt]() {
          ShowOpenChartIntoDialogQt(i);
          RcLoadInfoAllQt(rgbuilt);   // Its summary line just changed.
        });
    if (ppbInfo != NULL)
      QObject::connect(ppbInfo, &QPushButton::clicked, &dlg,
        [i, &rgbuilt]() {
          // Windows titles these "Set Chart #N Info", the plain caption
          // only for chart one (wdialog.cpp:1142).
          char szT[cchSzDef];
          if (i <= 1)
            sprintf2(S(szT), "%s", szTitleInfo);
          else
            sprintf2(S(szT), "Set Chart #%d Info", i);
          ShowChartInfoForQt(rgpci[i], szT);
          RcLoadInfoAllQt(rgbuilt);
        });
  }

  // Windows numbers these backwards: radio 0 is the relationship value 0,
  // and each one after it is the next negative value (rcDual downwards).
  i = us.nRel;
  if (i > rcDual)
    i = 0;
  else if (i < rcHexaWheel)
    i = rcDual;
  RcLoadRadioQt(rgbuilt, 1, 6, -i);
  for (i = 2; i <= 5; i++) {
    QCheckBox *pcb = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dx", i);
    if (pcb != NULL)
      pcb->setChecked(rgfProg[i] != 0);
  }

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  if (dlg.exec() != QDialog::Accepted)
    return;

  SetRelQt(-NRcStoreRadioQt(rgbuilt, 1, 6, 0));
  for (i = 2; i <= 5; i++) {
    QCheckBox *pcb = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dx", i);
    if (pcb != NULL)
      rgfProg[i] = pcb->isChecked();
  }
  RecastAndRedrawQt();
}


// Chart list, equivalent to Windows' DlgList: the list of charts held in
// memory (is.rgci / is.cci), which FInputData() populates automatically
// when it reads a multi chart file (AAF, Quick*Chart, Astrodatabank, or
// Solar Fire text -- see the FAppendCIList() calls in io.cpp), and which
// Open Charts in Folder also fills. Charts can be sorted, filtered,
// edited, deleted, loaded into any of the six chart slots, or copied back
// out of one.

// Chart List, transcribed from dlgList. The list holds every chart read in
// this session; the buttons down the right sort it, move a chart into one
// of the six slots or out of one, edit or delete entries, and the two at
// the bottom filter what's shown by name and location.

// Refill the list, optionally keeping only rows matching the filter
// fields, and return how many were shown. rgiciQt maps row to chart.
static QVector<int> s_rgiciQt;

static void RcFillChartListQt(QListWidget *plist, QLabel *plSize,
  QLineEdit *peName, QLineEdit *peLoc, flag fFilter)
{
  char sz[cchSzLine], sz1[cchSzDef], sz2[cchSzDef];
  int i, i2 = 0, j, nSav;
  flag fSav;
  CI *pci;
#ifdef EXPRESS
  CI ciT;
  CP cpT;
  flag fRet;
#endif

  if (plist == NULL)
    return;
  plist->clear();
  s_rgiciQt.clear();
  sz1[0] = sz2[0] = chNull;
  if (fFilter) {
    if (peName != NULL)
      sprintf2(S(sz1), "%.*s", cchSzDef-1,
        BaStrQt(peName->text()).constData());
    if (peLoc != NULL)
      sprintf2(S(sz2), "%.*s", cchSzDef-1,
        BaStrQt(peLoc->text()).constData());
  }
  for (i = 0; i < is.cci; i++) {
    pci = &is.rgci[i];
    if (fFilter) {
      if (*sz1) {
        // A chart with no name cannot contain a name to match, so it
        // filters out -- and asking is not optional. ciDefa.nam is NULL
        // until astrolog.as sets it with "-zj", so a run started where
        // that file is not found has a NULL name on every chart the
        // Chart List's "Copy From slot" appends, and filtering one of
        // those dumped core in both builds. The rest of the program
        // tests these two with FSzSet(); only the three list filters
        // did not.
        if (!FSzSet(pci->nam))
          continue;
        for (j = 0; pci->nam[j]; j++)
          if (FEqSzSubI(sz1, &pci->nam[j]))
            break;
        if (!pci->nam[j])
          continue;
      }
      if (*sz2) {
        // The same for the location.
        if (!FSzSet(pci->loc))
          continue;
        for (j = 0; pci->loc[j]; j++)
          if (FEqSzSubI(sz2, &pci->loc[j]))
            break;
        if (!pci->loc[j])
          continue;
      }
#ifdef EXPRESS
      // May want to skip current chart if AstroExpression says to do so.
      // Windows' DlgList has always done this and this list never did, so
      // an expression that narrowed the chart list there did nothing here.
      // Cast the candidate chart so the expression can see its positions,
      // then put the real one back: this runs once per chart in the list.
      if (!us.fExpOff && FSzSet(us.szExpListF)) {
        cpT = cp0; ciT = ciCore;
        ciCore = *pci;
        CastChart(-1);
        ExpSetN(iLetterZ, i);
        fRet = !NParseExpression(us.szExpListF);
        ciCore = ciT;
        cp0 = cpT;
        if (fRet)
          continue;
      }
#endif
    }
    j = DayOfWeek(pci->mon, pci->day, pci->yea);
    nSav = us.fAnsiChar; us.fAnsiChar = 2;
    fSav = us.fGraphics; us.fGraphics = fTrue;
    sprintf2(S(sz), "%.3s %s %s (%cT Zone %s) %s %s%s%s", szDay[j],
      SzDate(pci->mon, pci->day, pci->yea, 3), SzTim(pci->tim),
      ChDst(pci->dst), SzZone(pci->zon), SzLocation(pci->lon, pci->lat),
      SzSet(pci->nam), FSzSet(pci->nam) && FSzSet(pci->loc) ? "; " : "",
      SzSet(pci->loc));
    us.fAnsiChar = nSav; us.fGraphics = fSav;
    plist->addItem(StrSzQt(sz));
    s_rgiciQt.append(i);
    i2++;
  }
  if (i2 <= 0) {
    plist->addItem("(No charts in list)");
    s_rgiciQt.append(-1);
  }
  if (plSize != NULL)
    plSize->setText(QString("List size: %1").arg(i2));
}


void ShowChartListDialogQt()
{
  QDialog dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;

  dlg.setWindowTitle(szTitleList);
  RcBuildDialogQt(&dlg, rgctlList, cctlList, dxList, dyList, &rgbuilt);

  QListWidget *plist = (QListWidget *)PwRcFindQt(rgbuilt, "dlLi");
  QLabel *plSize = (QLabel *)PwRcFindIdxQt(rgbuilt, "ds", 1);
  QLineEdit *peName = (QLineEdit *)PwRcFindQt(rgbuilt, "deLi_n");
  QLineEdit *peLoc = (QLineEdit *)PwRcFindQt(rgbuilt, "deLi_l");
  RcFillChartListQt(plist, plSize, peName, peLoc, fFalse);
  RcLoadRadioQt(rgbuilt, 1, 5, 0);    // Sort by: date
  RcLoadRadioQt(rgbuilt, 6, 6, 0);    // Slot: 1st

  // The selected chart, or -1 when the row is the "no charts" placeholder.
  auto iciSel = [plist]() -> int {
    int iRow = NListSelRowQt(plist);
    return (iRow >= 0 && iRow < s_rgiciQt.size()) ? s_rgiciQt[iRow] : -1;
  };
  auto iSlot = [&rgbuilt]() -> int {
    return NRcStoreRadioQt(rgbuilt, 6, 6, 0) + 1;
  };
  // Whether the list on screen is currently narrowed. Windows keeps the
  // same state in a static "fFilter" and uses it for one thing beyond
  // redrawing: see the OK handling at the end of this function.
  flag fFiltered = fFalse;
  auto refill = [plist, plSize, peName, peLoc, &fFiltered](flag fFilter) {
    fFiltered = fFilter;
    RcFillChartListQt(plist, plSize, peName, peLoc, fFilter);
  };
  // Refill and put the highlight back where it was, which is what Windows
  // does after the actions that leave the list on screen: it remembers the
  // row, refills, clamps to the new length and re-selects (LB_SETCURSEL,
  // wdialog.cpp:1019). Without it the selection is lost every time, so
  // deleting three charts means selecting three times.
  //
  // Sort, Delete All, Filter and Remove Filter do NOT restore it there,
  // and do not here: they are the four that fall outside that block.
  // A row of -1 means nothing was selected, and Windows leaves that alone
  // rather than inventing a selection, so this does too.
  auto refillAt = [plist, refill](int iRow) {
    refill(fFalse);
    if (plist == NULL || iRow < 0)
      return;
    int cRow = s_rgiciQt.size();
    // One row holding -1 is the "(No charts in list)" placeholder.
    if (cRow < 1 || (cRow == 1 && s_rgiciQt[0] < 0))
      return;
    plist->setCurrentRow(iRow < cRow ? iRow : cRow - 1);
  };

  struct { CONST char *szId; int nAct; } rgbut[] = {
    {"dbLi_sl", 0}, {"dbLi_da", 1}, {"dbLi_f", 2}, {"dbLi_fr", 3},
    {"dbLi_st", 4}, {"dbLi_cf", 5}, {"dbLi_ec", 6}, {"dbLi_dc", 7} };
  for (int i = 0; i < (int)(sizeof(rgbut)/sizeof(rgbut[0])); i++) {
    QPushButton *ppb = (QPushButton *)PwRcFindQt(rgbuilt, rgbut[i].szId);
    if (ppb == NULL)
      continue;
    int nAct = rgbut[i].nAct;
    QObject::connect(ppb, &QPushButton::clicked, &dlg,
      [nAct, &rgbuilt, plist, iciSel, iSlot, refill, refillAt]() {
        int ici = iciSel(), i2;
        int iRow = NListSelRowQt(plist);
        switch (nAct) {
        case 0:                                   // Sort List
          FSortCIList(NRcStoreRadioQt(rgbuilt, 1, 5, 0));
          refill(fFalse);
          return;
        case 1:                                   // Delete All
          is.cci = 0; refill(fFalse); return;
        case 2: refill(fTrue); return;            // Filter
        case 3:                                   // Remove Filter
          refill(fFalse); return;
        }
        if (ici < 0 && nAct != 5) {
          QMessageBox::warning(gi.qwind, szAppName,
            "Can't do operation because no chart in list is selected.");
          return;
        }
        switch (nAct) {
        case 4:                                   // Set To Slot
          *rgpci[iSlot()] = is.rgci[ici];
          is.iciCur = ici;
          if (iSlot() == 1)
            ciCore = is.rgci[ici];
          RecastAndRedrawQt();
          // Nothing about the list changed, so it is not refilled at all
          // -- which is also why Windows returns here rather than falling
          // into its own refill.
          return;
        case 5:                                   // Copy From slot
          FAppendCIList(rgpci[iSlot()]);
          // The chart just added is the one to highlight, as Windows does
          // with its "j = is.cci-1".
          refillAt(is.cci - 1);
          return;
        case 6:                                   // Edit Chart
          {
            char szT[cchSzDef];
            sprintf2(S(szT), "Set Chart List #%d Info", ici + 1);
            ShowChartInfoForQt(&is.rgci[ici], szT);
          }
          break;
        case 7:                                   // Delete Chart
          i2 = is.cci - 1 - ici;
          if (i2 > 0)
            CopyRgb((pbyte)&is.rgci[ici+1], (pbyte)&is.rgci[ici],
              i2*sizeof(CI));
          is.cci--;
          break;
        }
        refillAt(iRow);
      });
  }

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindQt(rgbuilt, "dbLi_sl"));
  if (dlg.exec() != QDialog::Accepted)
    return;

  // OK loads the highlighted chart into the chosen slot, as Windows does.
  int ici = iciSel();
  if (ici >= 0) {
    *rgpci[iSlot()] = is.rgci[ici];
    is.iciCur = ici;
    if (iSlot() == 1)
      ciCore = is.rgci[ici];
    RecastAndRedrawQt();
    return;
  }

  // And with nothing selected, a filter that is showing becomes
  // PERMANENT: FilterCIList() drops the charts that do not match out of
  // is.rgci[] for good. Windows does exactly this and says so --
  // "Only permanently filter on OK if no chart is selected."
  // (wdialog.cpp:1023). Plan item 42's pass over this dialog ported the
  // display half of the filter, including the AstroExpression, and left
  // this half behind: pressing Filter and then OK narrowed the list on
  // Windows and threw the narrowing away here.
  if (fFiltered && peName != NULL && peLoc != NULL) {
    QByteArray baName = BaStrQt(peName->text());
    QByteArray baLoc = BaStrQt(peLoc->text());
    FilterCIList(baName.constData(), baLoc.constData());
  }
}


// Load every chart file in a folder into the chart list, equivalent to
// Windows' DlgOpenDir. Windows builds this on FindFirstFile inside a
// WSETUP-only block; QDir does the same job portably. Astrolog's own
// default data files are skipped, same as there, since a folder of charts
// often sits alongside them.

// Load every chart file in one folder into the chart list, and say how
// many. Split out from the dialog below so it can be driven without a
// directory picker in front of it -- the same reason PrintChartToQt()
// is split out of PrintChartQt().

static int COpenChartDirQt(CONST QString &qsDir)
{
  QDir dir(qsDir);
  // "Save Chart Info Files in Old Style Format" (dxFi_Yo, us.fWriteOld)
  // widens this to every file in the folder, and stops excluding the
  // three default data files -- which is what OpenDir() does in shared
  // core and what Windows' DlgOpenDir advertises in its own title,
  // "Astrolog *.as" against "Astrolog *.*". An old-format chart file has
  // no extension of its own to filter on, so narrowing to "*.as" while
  // that box is ticked means the folder reads as empty.
  //
  // This dialog does NOT simply call OpenDir(), and deliberately: that
  // function matches ".as" case sensitively on its POSIX branch, so a
  // folder of ".AS" files copied from a Windows install reads as empty
  // on Linux; it does not sort, so the list order is whatever readdir
  // hands back; and it says nothing when a folder yields no charts.
  // Those three are worth keeping. Honouring us.fWriteOld is what was
  // missing.
  flag fAll = us.fWriteOld;
  QStringList qslFiles = dir.entryList(fAll ? QStringList("*") :
    (QStringList() << "*.as" << "*.AS"), QDir::Files, QDir::Name);
  CI ciT = ciCore;
  int cAdded = 0;

  for (CONST QString &qsFile : qslFiles) {
    if (!fAll &&
      (qsFile.compare(DEFAULT_INFOFILE, Qt::CaseInsensitive) == 0 ||
      qsFile.compare(DEFAULT_ATLASFILE, Qt::CaseInsensitive) == 0 ||
      qsFile.compare(DEFAULT_TIMECHANGE, Qt::CaseInsensitive) == 0))
      continue;
    QByteArray ba = dir.filePath(qsFile).toLocal8Bit();
    if (!FInputData(ba.constData()))
      break;
    if (!FAppendCIList(&ciCore))
      break;
    cAdded++;
  }
  ciCore = ciT;
  return cAdded;
}


void ShowOpenChartDirDialogQt()
{
  QFileDialog dlg(gi.qwind, "Open Charts in Folder",
    StrLastDirQt(QString("Open Charts in Folder")));

  dlg.setFileMode(QFileDialog::Directory);
  SizeFileDlgQt(&dlg);
  QString qsDir = dlg.exec() != QDialog::Accepted ||
    dlg.selectedFiles().isEmpty() ? QString() : dlg.selectedFiles()[0];
  if (qsDir.isEmpty())
    return;
  NoteLastDirQt(QString("Open Charts in Folder"), qsDir);
  if (COpenChartDirQt(qsDir) <= 0) {
    QMessageBox::warning(gi.qwind, szAppName,
      "No chart files were loaded from that folder.");
    return;
  }
  RecastAndRedrawQt();
}

#ifdef QTTEST
int COpenChartDirTestQt(CONST char *szDir)
{
  return COpenChartDirQt(QString::fromUtf8(szDir));
}
#endif


// Save the chart list, equivalent to Windows' cmdSaveList: the same
// FOutputData() path as the other save formats, with the chart list
// write format selected.

void ShowSaveChartListDialogQt()
{
  if (FNoWriteQt())
    return;
  if (is.cci <= 0) {
    QMessageBox::warning(gi.qwind, szAppName,
      "There is no chart list in memory.");
    return;
  }
  SaveFileAsQt("Save Chart List", NULL, "Astrolog Files (*.as)", "as", 'l',
    FOutputData, "Could not write that chart list file.");
}


// Colors, equivalent to Windows' DlgColor: the 16 slot standard palette,
// the four element colors, the seven ray colors, and the scribble pen and
// wheel corner colors. Each is set by color name the same way SzColor()
// and NParseSz() format and parse them elsewhere in Astrolog.

// One color field: an editable combo listing the color names, since that
// is what Windows offers. "nExtra" follows SetEditColor()'s convention --
// 0 for plain colors only, higher values progressively admitting the
// symbolic entries past them (Element, Ray, Star, Planet, Auto), which
// only some fields accept.
// Populate a color list that already exists, which is what the transcribed
// dialogs need -- the resource placed the combo box, this just fills it.
static void FillColorComboQt(QComboBox *pcb, KI ki, int nExtra)
{
  int i, iMax = cColor2 + (nExtra > 0)*(nExtra + 1);

  if (pcb == NULL)
    return;
  pcb->setEditable(true);
  // addItem() before setEditText(): see the Progressions dialog.
  // The same skip Windows' SetEditColor() makes after White: past the
  // ten extra palette colours, and for the fields taking one symbolic
  // entry, past the ones before it. Listing all of them offered "Element"
  // and "Ray" to fields whose own OK then refused them.
  for (i = 0; i < iMax; i++) {
    pcb->addItem(szColor[i]);
    if (i == kWhite)
      i += (cColor2 - cColor) + (nExtra >= 2)*nExtra;
  }
  pcb->setEditText(SzColor(ki));
}

static int NColorFromComboQt(QComboBox *pcb);

static int NColorFromComboQt(QComboBox *pcb)
{
  QByteArray ba = BaStrQt(pcb->currentText());
  return NParseSz(ba.constData(), pmColor);
}

// Object restriction (show/hide), equivalent to Windows' DlgRestrict,
// DlgStar, and DlgMoons -- one implementation for all of them, since they
// differ only in title, object range, which ignore array they edit, and
// which quick buttons they offer. (Windows likewise drives the first two
// with a single DlgRestrict keyed off wi.wCmd.)
//
// Checkbox polarity follows Windows: the label is the bare object name
// and a *checked* box means restricted, i.e. hidden. That reads backwards
// at first glance, but it's what a Windows user's muscle memory expects,
// and inverting it is the one difference that would silently produce the
// opposite chart.


// The restriction dialogs, transcribed from dlgRestrict, dlgStar and
// dlgMoons: every checkbox, group box, button and the icon sit at the
// coordinates the resource gives them.
//
// Checkbox polarity follows Windows: the label is the object's name and a
// *checked* box means restricted, i.e. hidden. That reads backwards at
// first glance, but it is what a Windows user expects, and inverting it is
// the one difference that would silently produce the opposite chart.

// What one of a restriction dialog's quick buttons does to its range.
enum { resSet, resClear, resToggle, resCopy };

typedef struct {
  CONST char *szId;   // Resource symbol of the button.
  int nIdx;           // Its index, or -1 when the symbol carries none.
  int nAction, lo, hi;
  CONST byte *rgSource;
  // Relabel the button, or absent to keep what astrolog.rc gave it. One
  // resource dialog serves two commands here, so a label that is right
  // for one of them is wrong for the other, and Windows overrides it at
  // WM_INITDIALOG rather than carrying a second dialog. Rows that do not
  // relabel leave this off, which value-initialises it to NULL.
  //
  // tools/rc_mnemonic_audit.py cannot see a label set here, because it
  // reads astrolog.rc -- and it cannot see Windows' SetDlgItemText
  // either, so the two sides of an override are level only by hand.
  CONST char *szLabel;
} RCRESBUT;

static void ShowRcRestrictQt(CONST char *szTitle, CONST RCCTL *rgctl,
  int cctl, int dxDlg, int dyDlg, int lo, int hi, byte *rgignore,
  CONST RCRESBUT *rgbut, int cbut)
{
  QDialog dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QVector<QCheckBox *> rgpcb;
  int i;

  dlg.setWindowTitle(szTitle);
  RcBuildDialogQt(&dlg, rgctl, cctl, dxDlg, dyDlg, &rgbuilt);

  // The checkbox numbering is one based over the dialog's object range.
  rgpcb.resize(hi - lo + 1);
  for (i = 0; i < rgbuilt.size(); i++) {
    CONST RCCTL *pctl = rgbuilt[i].pctl;
    if (rgbuilt[i].pw == NULL || pctl == NULL || pctl->nType != ctlCheck)
      continue;
    int iObj = lo + pctl->nIdx - 1;
    if (pctl->nIdx < 1 || !FBetween(iObj, lo, hi))
      continue;
    QCheckBox *pcb = (QCheckBox *)rgbuilt[i].pw;
    pcb->setChecked(rgignore[iObj] != 0);
    // A slot the user renamed -- through Object Selections, the Custom
    // Objects dialog, or -YD -- shows the name they gave it rather than
    // the one astrolog.rc baked in. Reassigning a uranian or dwarf slot
    // and then finding "Vulcan" in this list is exactly the confusion
    // Object Selections exists to remove.
    //
    // Only when it IS renamed, which is what FObjDispCustom() asks. The
    // resource labels carry mnemonics -- "&Earth", "M&oon", "Ur&anus",
    // "Vu&lcan" -- and overwriting unconditionally would drop the
    // accelerator from every box in the dialog. A name the user typed
    // has no assigned accelerator to lose. tools/rc_mnemonic_audit.py
    // reads astrolog.rc and cannot see a relabel done here, the same
    // blind spot the RCRESBUT button overrides above sit in.
    if (FObjDispCustom(iObj))
      pcb->setText(StrSzQt(szObjDisp[iObj]));
    rgpcb[iObj - lo] = pcb;
  }

  for (i = 0; i < cbut; i++) {
    CONST RCRESBUT *pbut = &rgbut[i];
    QPushButton *ppb = (QPushButton *)(pbut->nIdx >= 0 ?
      PwRcFindIdxQt(rgbuilt, pbut->szId, pbut->nIdx) :
      PwRcFindQt(rgbuilt, pbut->szId));
    if (ppb == NULL)
      continue;
    if (pbut->szLabel != NULL)
      ppb->setText(QString::fromLatin1(pbut->szLabel));
    QObject::connect(ppb, &QPushButton::clicked, &dlg,
      [&rgpcb, pbut, lo, hi]() {
        int jlo = Max(pbut->lo, lo), jhi = Min(pbut->hi, hi);
        for (int j = jlo; j <= jhi; j++) {
          QCheckBox *pcb = rgpcb[j - lo];
          if (pcb == NULL)
            continue;
          switch (pbut->nAction) {
          case resSet:    pcb->setChecked(fTrue);              break;
          case resClear:  pcb->setChecked(fFalse);             break;
          case resToggle: pcb->setChecked(!pcb->isChecked());  break;
          case resCopy:   pcb->setChecked(pbut->rgSource[j] != 0); break;
          }
        }
      });
  }

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  if (dlg.exec() != QDialog::Accepted)
    return;
  for (i = lo; i <= hi; i++)
    if (rgpcb[i - lo] != NULL)
      rgignore[i] = rgpcb[i - lo]->isChecked();
  AdjustRestrictions();
  // Windows re-derives the Setting menu's category checkmarks here.
  SyncRestrictMenuQt();
  RecastAndRedrawQt();
}


void ShowRestrictDialogQt()
{
  CONST RCRESBUT rgbut[] = {
    {"dbRe_R",    0, resSet,    0,       dwarfHi, NULL},
    {"dbRe_R",    1, resClear,  0,       dwarfHi, NULL},
    {"dbRe_R",   -1, resToggle, oMain+1, oCore,   NULL},
    {"dbRe_RC",  -1, resToggle, cuspLo,  cuspHi,  NULL},
    {"dbRe_Ru",  -1, resToggle, uranLo,  uranHi,  NULL},
    {"dbRe_Ry",  -1, resToggle, dwarfLo, dwarfHi, NULL},
    {"dbRT",     -1, resCopy,   0,       dwarfHi, ignore2.rgn},
    {"dbRe_YRi", -1, resCopy,   0,       dwarfHi, ignoreMem} };

  ShowRcRestrictQt(szTitleRestrict, rgctlRestrict, cctlRestrict,
    dxRestrict, dyRestrict, 0, dwarfHi, ignore.rgn,
    rgbut, (int)(sizeof(rgbut)/sizeof(RCRESBUT)));
}


void ShowStarRestrictDialogQt()
{
  CONST RCRESBUT rgbut[] = {
    {"dbSt_RU", 0, resSet,   starLo, starHi, NULL},
    {"dbSt_RU", 1, resClear, starLo, starHi, NULL} };

  ShowRcRestrictQt(szTitleStar, rgctlStar, cctlStar,
    dxStar, dyStar, starLo, starHi, ignore.rgn,
    rgbut, (int)(sizeof(rgbut)/sizeof(RCRESBUT)));
}

// Windows drives this from the same dlgRestrict, only editing ignore2 and
// offering a copy from the standard set rather than the transit one.
void ShowTransitRestrictDialogQt()
{
  CONST RCRESBUT rgbut[] = {
    {"dbRe_R",    0, resSet,    0,       dwarfHi, NULL},
    {"dbRe_R",    1, resClear,  0,       dwarfHi, NULL},
    {"dbRe_R",   -1, resToggle, oMain+1, oCore,   NULL},
    {"dbRe_RC",  -1, resToggle, cuspLo,  cuspHi,  NULL},
    {"dbRe_Ru",  -1, resToggle, uranLo,  uranHi,  NULL},
    {"dbRe_Ry",  -1, resToggle, dwarfLo, dwarfHi, NULL},
    // Both of these differ from the standard dialog above, and both were
    // wrong here. astrolog.rc labels dbRT "Copy &from Transit Restriction
    // Set", which is right in the dialog that edits ignore[] and exactly
    // backwards in this one, where the button copies the STANDARD set in.
    // Windows relabels it at WM_INITDIALOG (DlgRestrict, wdialog.cpp);
    // this build showed the resource's text, so it told the user it was
    // about to do the opposite of what it does. Reported from daily use.
    {"dbRT",     -1, resCopy,   0,       dwarfHi, ignore.rgn,
      "Copy &From Standard Restriction Set"},
    // And Recall handed back ignoreMem, the remembered STANDARD set, in
    // the dialog that edits the transit one. InitRestrictions()
    // (astrolog.cpp) stores both; Windows reads ignore2Mem here and
    // nothing in this build did.
    {"dbRe_YRi", -1, resCopy,   0,       dwarfHi, ignore2Mem} };

  ShowRcRestrictQt("Transit Object Restrictions", rgctlRestrict,
    cctlRestrict, dxRestrict, dyRestrict, 0, dwarfHi, ignore2.rgn,
    rgbut, (int)(sizeof(rgbut)/sizeof(RCRESBUT)));
}


// Default chart info, equivalent to Windows' DlgDefault: the location/
// elevation/temperature/etc that a new chart starts out with, and what
// "now" charts use for a location.

void ShowDefaultInfoDialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  char sz[cchSzMax];
  int nSavChar;

  dlg.setWindowTitle(szTitleDefault);
  RcBuildDialogQt(&dlg, rgctlDefault, cctlDefault, dxDefault, dyDefault,
    &rgbuilt);

  QComboBox *pcbDst = (QComboBox *)PwRcFindQt(rgbuilt, "dcDeDst");
  QComboBox *pcbZon = (QComboBox *)PwRcFindQt(rgbuilt, "dcDeZon");
  QComboBox *pcbCor = (QComboBox *)PwRcFindQt(rgbuilt, "dcDeCor");
  QComboBox *pcbLon = (QComboBox *)PwRcFindQt(rgbuilt, "dcDeLon");
  QComboBox *pcbLat = (QComboBox *)PwRcFindQt(rgbuilt, "dcDeLat");
  QComboBox *pcbElv = (QComboBox *)PwRcFindQt(rgbuilt, "dcDeElv");
  QComboBox *pcbTmp = (QComboBox *)PwRcFindQt(rgbuilt, "dcDeTmp");
  QLineEdit *peName = (QLineEdit *)PwRcFindQt(rgbuilt, "deDeNam");
  QLineEdit *peLoc = (QLineEdit *)PwRcFindQt(rgbuilt, "deDeLoc");
  QListWidget *plist = (QListWidget *)PwRcFindQt(rgbuilt, "dlIn");

  // Formatted the way Windows' DlgDefault does it (SetEditSZOA), not as
  // raw numbers -- see ShowChartInfoForQt() for the same treatment and
  // the reasoning about SzLocation()'s degree byte.
  FillComboQt(pcbDst, SzDstEditQt(ciDefa.dst), RgstrDstQt());
  FillComboQt(pcbZon, SzZoneEditQt(ciDefa.zon), RgstrZoneQt());
  nSavChar = us.fAnsiChar; us.fAnsiChar = fFalse;
  sprintf2(S(sz), "%s", SzLocation(ciDefa.lon, ciDefa.lat));
  us.fAnsiChar = nSavChar;
  sz[is.ichLocSplit] = chNull;
  FillComboQt(pcbLon, SzCoordEditQt(&sz[0]), RgstrLonQt());
  FillComboQt(pcbLat, SzCoordEditQt(&sz[is.ichLocSplit+1]), RgstrLatQt());
  FillComboQt(pcbElv, SzElevation(us.elvDef),
    QStringList() << "0m" << "1000ft");
  FillComboQt(pcbTmp, SzTemperature(us.tmpDef),
    QStringList() << "0C" << "32F");
  FillComboQt(pcbCor, QString::number(us.lTimeAddition),
    QStringList() << "60" << "0" << "-60");
  if (peName != NULL)
    peName->setText(StrSzQt(FSzSet(ciDefa.nam) ? ciDefa.nam : ""));
  if (peLoc != NULL)
    peLoc->setText(StrSzQt(FSzSet(ciDefa.loc) ? ciDefa.loc : ""));

#ifdef ATLAS
  // The atlas buttons, which this port didn't have at all.
  CI ciT = ciDefa;
  QPushButton *ppbCity = (QPushButton *)PwRcFindQt(rgbuilt, "dbInCity");
  QPushButton *ppbCoor = (QPushButton *)PwRcFindQt(rgbuilt, "dbInCoor");
  QPushButton *ppbChan = (QPushButton *)PwRcFindQt(rgbuilt, "dbInChan");
  QPushButton *ppbAppl = (QPushButton *)PwRcFindQt(rgbuilt, "dbInAppl");
  if (ppbCity != NULL)
    QObject::connect(ppbCity, &QPushButton::clicked, &dlg,
      [plist, peLoc, pcbLon, pcbLat, &ciT]() {
        RcAtlasRunQt(plist, 0, peLoc, pcbLon, pcbLat, &ciT); });
  if (ppbCoor != NULL)
    QObject::connect(ppbCoor, &QPushButton::clicked, &dlg,
      [plist, peLoc, pcbLon, pcbLat, &ciT]() {
        RcAtlasRunQt(plist, 1, peLoc, pcbLon, pcbLat, &ciT); });
  if (ppbChan != NULL)
    QObject::connect(ppbChan, &QPushButton::clicked, &dlg,
      [plist, peLoc, pcbLon, pcbLat, &ciT]() {
        RcAtlasRunQt(plist, 2, peLoc, pcbLon, pcbLat, &ciT); });
  if (ppbAppl != NULL)
    QObject::connect(ppbAppl, &QPushButton::clicked, &dlg,
      [plist, &rgbuilt]() {
        RcAtlasApplyQt(plist, rgbuilt, fTrue); });
#endif

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindQt(rgbuilt, "dcDeDst"));
  CI ci;
  QByteArray ba;

LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  ci = ciDefa;
  if (pcbDst != NULL) { ba = BaStrQt(pcbDst->currentText());
    ci.dst = RParseSz(ba.constData(), pmDst); }
  if (pcbZon != NULL) { ba = BaStrQt(pcbZon->currentText());
    ci.zon = RParseSz(ba.constData(), pmZon); }
  if (pcbLon != NULL) { ba = BaStrQt(pcbLon->currentText());
    ci.lon = RParseSz(ba.constData(), pmLon); }
  if (pcbLat != NULL) { ba = BaStrQt(pcbLat->currentText());
    ci.lat = RParseSz(ba.constData(), pmLat); }
  if (!FValidDst(ci.dst))
    { ErrorEnsureRQt(&dlg, ci.dst, "daylight saving"); goto LAgain; }
  if (!FValidZon(ci.zon))
    { ErrorEnsureRQt(&dlg, ci.zon, "time zone"); goto LAgain; }
  if (!FValidLon(ci.lon))
    { ErrorEnsureRQt(&dlg, ci.lon, "longitude"); goto LAgain; }
  if (!FValidLat(ci.lat))
    { ErrorEnsureRQt(&dlg, ci.lat, "latitude"); goto LAgain; }
  if (pcbElv != NULL) { ba = BaStrQt(pcbElv->currentText());
    us.elvDef = RParseSz(ba.constData(), pmElv); }
  if (pcbTmp != NULL) { ba = BaStrQt(pcbTmp->currentText());
    us.tmpDef = RParseSz(ba.constData(), pmTmp); }
  if (pcbCor != NULL)
    us.lTimeAddition = NFieldQt(pcbCor->currentText());
  // SzClone and assign, NOT FCloneSz. A CI's nam and loc are copied
  // around by value all over this program -- ciCore into ciMain, ciTwin
  // and the whole chart ring at startup, into ciSave by Store Chart Info,
  // into every entry of the chart list -- so several CIs share one
  // string, and nothing anywhere frees one. That is what SzClone() is
  // for, and why it deliberately un-counts its own allocation: these are
  // meant to outlive every copy. io.cpp does it this way in eight places
  // and wdialog.cpp, the oracle, in two.
  //
  // FCloneSz FREES the old pointer, so editing a name here pulled it out
  // from under every other CI still holding it -- ciMain's, which is what
  // the chart header prints from.
  if (peName != NULL)
    ci.nam = SzClone(BaStrQt(peName->text()).constData());
  if (peLoc != NULL)
    ci.loc = SzClone(BaStrQt(peLoc->text()).constData());
  ciDefa = ci;
  RecastAndRedrawQt();
}


// Transits, equivalent to Windows' DlgTransit: which transit chart type
// to show (if any), the date/time to transit to (ciTran), how much time
// the search covers, which kinds of event the search reports, and a few
// display options. Location comes from the default chart info the same
// way Windows does it.

// Transits, transcribed from dlgTransit. The first radio group picks
// which kind of transit chart to cast, the second how far the search runs,
// and the six "ignore" boxes filter what a search reports.

void ShowTransitDialogQt()
{
  CONST RCFLAG rgflag[] = {
    {"dxTr_YR0_s", -1, &us.fIgnoreSign,   fFalse},
    {"dxTr_YR0_d", -1, &us.fIgnoreDir,    fFalse},
    {"dxTr_YR1_l", -1, &us.fIgnoreDiralt, fFalse},
    {"dxTr_YR1_d", -1, &us.fIgnoreDirlen, fFalse},
    {"dxTr_YR2_",   0, &us.fIgnoreAlt0,   fFalse},
    {"dxTr_YR2_d", -1, &us.fIgnoreDisequ, fFalse},
    {"dxTr_p",     -1, &is.fProgress,     fFalse},
    {"dxTr_r",     -1, &is.fReturn,       fFalse},
    {"dxTr_",       5, &us.fListAuto,     fFalse},
    {"dxTr_g",     -1, &us.fGraphAll,     fFalse} };
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  char sz[cchSzMax];
  int mon, day, yea, nty, nd, n1, n2;
  real tim, dst, zon;

  dlg.setWindowTitle(szTitleTransit);
  RcBuildDialogQt(&dlg, rgctlTransit, cctlTransit, dxTransit, dyTransit,
    &rgbuilt);
  RcLoadFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));

  n1 = us.fInDay ? 1 : (us.fInDayInf ? 2 : (us.fInDayGra ? 3 :
    (us.fTransit ? 4 : (us.fTransitInf ? 5 : (us.fTransitGra ? 6 : 0)))));
  RcLoadRadioQt(rgbuilt, 1, 7, n1);
  n2 = us.fInDayMonth + us.fInDayYear +
    us.fInDayYear*(NAbs(us.nEphemYears) > 1);
  RcLoadRadioQt(rgbuilt, 8, 4, n2);

  QComboBox *pcbMon = (QComboBox *)PwRcFindQt(rgbuilt, "dcTrMon");
  QComboBox *pcbDay = (QComboBox *)PwRcFindQt(rgbuilt, "dcTrDay");
  QComboBox *pcbYea = (QComboBox *)PwRcFindQt(rgbuilt, "dcTrYea");
  QComboBox *pcbTim = (QComboBox *)PwRcFindQt(rgbuilt, "dcTrTim");
  QComboBox *pcbDst = (QComboBox *)PwRcFindQt(rgbuilt, "dcTrDst");
  QComboBox *pcbZon = (QComboBox *)PwRcFindQt(rgbuilt, "dcTrZon");
  QLineEdit *peYears = (QLineEdit *)PwRcFindQt(rgbuilt, "deTr_tY");
  QLineEdit *peDiv = (QLineEdit *)PwRcFindQt(rgbuilt, "deTr_d");

  sprintf2(S(sz), "%.3s", szMonth[FValidMon(MonT) ? MonT : 1]);
  FillComboQt(pcbMon, sz, RgstrMonthQt());
  FillComboQt(pcbDay, QString::number(DayT), RgstrDayQt());
  FillComboQt(pcbYea, QString::number(YeaT), RgstrYearQt());
  FillComboQt(pcbTim, StrTimEditQt(TimT), RgstrTimeQt());
  FillComboQt(pcbDst, SzDstEditQt(DstT), RgstrDstQt());
  FillComboQt(pcbZon, SzZoneEditQt(ZonT), RgstrZoneQt());
  if (peYears != NULL)
    peYears->setText(QString::number(us.nEphemYears));
  if (peDiv != NULL)
    peDiv->setText(QString::number(us.nDivision));

  WireNowButtonQt(&dlg, rgbuilt, "dbTr_tn",
    pcbMon, pcbDay, pcbYea, pcbTim, pcbDst, pcbZon);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindQt(rgbuilt, "dcTrMon"));
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  mon = pcbMon != NULL ?
    NParseSz(BaStrQt(pcbMon->currentText()).constData(), pmMon) : MonT;
  day = pcbDay != NULL ?
    NParseSz(BaStrQt(pcbDay->currentText()).constData(), pmDay) : DayT;
  yea = pcbYea != NULL ?
    NParseSz(BaStrQt(pcbYea->currentText()).constData(), pmYea) : YeaT;
  tim = pcbTim != NULL ?
    RParseSz(BaStrQt(pcbTim->currentText()).constData(), pmTim) : TimT;
  dst = pcbDst != NULL ?
    RParseSz(BaStrQt(pcbDst->currentText()).constData(), pmDst) : DstT;
  zon = pcbZon != NULL ?
    RParseSz(BaStrQt(pcbZon->currentText()).constData(), pmZon) : ZonT;
  nty = peYears != NULL ? NFieldQt(peYears->text()) : us.nEphemYears;
  nd = peDiv != NULL ? NFieldQt(peDiv->text()) : us.nDivision;

  if (!FValidMon(mon))           { ErrorEnsureQt(&dlg, mon, "month"); goto LAgain; }
  if (!FValidYea(yea))           { ErrorEnsureQt(&dlg, yea, "year"); goto LAgain; }
  if (!FValidDay(day, mon, yea)) { ErrorEnsureQt(&dlg, day, "day"); goto LAgain; }
  if (!FValidTim(tim))           { ErrorEnsureRQt(&dlg, tim, "time"); goto LAgain; }
  if (!FValidDst(dst))           { ErrorEnsureRQt(&dlg, dst, "daylight saving"); goto LAgain; }
  if (!FValidZon(zon))           { ErrorEnsureRQt(&dlg, zon, "time zone"); goto LAgain; }
  if (!FValidDivision(nd))       { ErrorEnsureQt(&dlg, nd, "searching divisions"); goto LAgain; }

  SetCI(ciTran, mon, day, yea, tim, dst, zon, ciDefa.lon, ciDefa.lat);
  us.nEphemYears = nty;
  RcStoreFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));
  us.nDivision = nd;

  n1 = NRcStoreRadioQt(rgbuilt, 1, 7, 0);
  n2 = NRcStoreRadioQt(rgbuilt, 8, 4, 0);
  us.fInDayMonth = (n2 >= 1);
  us.fInDayYear = us.fInDayMonth && n2 >= 2;
  if (n2 == 2 && NAbs(us.nEphemYears) > 1)
    us.nEphemYears = 0;

  // The chart type flags are set by switching to the mode the first radio
  // group chose, which is what routes through SetChartModeQt() here where
  // Windows sets wi.nMode and lets ProcessState() sort the flags out.
  switch (n1) {
  case 1: SetChartModeQt(gTraTraTim); break;
  case 2: SetChartModeQt(gTraTraInf); break;
  case 3: SetChartModeQt(gTraTraGra); break;
  case 4: SetChartModeQt(gTraNatTim); break;
  case 5: SetChartModeQt(gTraNatInf); break;
  case 6: SetChartModeQt(gTraNatGra); break;
  default:
    if (us.fInDay || us.fInDayInf || us.fInDayGra ||
      us.fTransit || us.fTransitInf || us.fTransitGra)
      SetChartModeQt(gWheel);
  }

  // Windows' tail (wdialog.cpp, DlgTransit's IDOK). Only the two "graph"
  // types are drawn; the rest are lists, and a list rendered as graphics
  // comes out as a wheel with nothing cast into it -- every object sitting
  // at 0 Aries. SetChartModeQt() turns graphics on, so this has to follow
  // it rather than precede it.
  if (n1 == 3 || n1 == 6)
    us.nEphemYears = (n2 <= 2 ? 1 : (nty <= 1 ? 5 : nty));
  else {
    if (n1 > 0)
      us.fGraphics = fFalse;
    if (n1 == 2)
      us.fProgress = is.fProgress;
  }
  SyncGraphicsMenuQt();
  RecastAndRedrawQt();
}


// Progressions, equivalent to Windows' DlgProgress: whether to show a
// progressed chart, what kind, how fast it progresses, and the date to
// progress to (ciTran, shared with the Transits dialog).

// Preset progression rates, as offered by Windows' two dropdowns. Those
// live in wdialog.cpp, which isn't compiled into the QT build, so they're
// duplicated here.
static CONST char *rgszProgQt[4] =
  {"Primary", "Secondary", "Tertiary2", "Tertiary1"};
static CONST real rgrProgQt[4] =
  {rDayInYear * rDegMax, rDayInYear, 29.530588, 27.321661};
static CONST char *rgszProgCuspQt[2] = {"Quotidian", "Solar"};
static CONST real rgrProgCuspQt[2] = {1.0, rDayInYear};
static CONST char *rgszProgArcQt[4] =
  {"Solar Arc", "Solar Arc in RA", "Naibod", "Naibod in RA"};

// Progressions, transcribed from dlgProgress.

void ShowProgressDialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  char sz[cchSzMax], szT[cchSzDef];
  int npO, npa, mon, day, yea, i;
  real tim, dst, zon, rd, rC;

  dlg.setWindowTitle(szTitleProgress);
  RcBuildDialogQt(&dlg, rgctlProgress, cctlProgress, dxProgress, dyProgress,
    &rgbuilt);

  QCheckBox *pcbOn = (QCheckBox *)PwRcFindQt(rgbuilt, "dxPr_p");
  QCheckBox *pcbRAMC = (QCheckBox *)PwRcFindQt(rgbuilt, "dxPr_pc");
  QComboBox *pcbRate = (QComboBox *)PwRcFindQt(rgbuilt, "dcPr_pd");
  QComboBox *pcbCusp = (QComboBox *)PwRcFindQt(rgbuilt, "dcPr_pC");
  QLineEdit *peArc = (QLineEdit *)PwRcFindQt(rgbuilt, "dePr_pO");
  QComboBox *pcbArcType = (QComboBox *)PwRcFindQt(rgbuilt, "dcPr_pa");
  QCheckBox *pcbConverse = (QCheckBox *)PwRcFindQt(rgbuilt, "dxPr_pv");
  QComboBox *pcbMon = (QComboBox *)PwRcFindQt(rgbuilt, "dcPrMon");
  QComboBox *pcbDay = (QComboBox *)PwRcFindQt(rgbuilt, "dcPrDay");
  QComboBox *pcbYea = (QComboBox *)PwRcFindQt(rgbuilt, "dcPrYea");
  QComboBox *pcbTim = (QComboBox *)PwRcFindQt(rgbuilt, "dcPrTim");
  QComboBox *pcbDst = (QComboBox *)PwRcFindQt(rgbuilt, "dcPrDst");
  QComboBox *pcbZon = (QComboBox *)PwRcFindQt(rgbuilt, "dcPrZon");

  if (pcbOn != NULL)
    pcbOn->setChecked(us.fProgress != 0);
  if (pcbRAMC != NULL)
    pcbRAMC->setChecked(us.fProgRAMC != 0);
  RcLoadRadioQt(rgbuilt, 1, 3, us.nProgress == ptCast ? 0 :
    (us.nProgress == ptMixed ? 1 : 2));

  // The rate and cusp lists offer named presets with their values, while
  // the field itself takes a number, as Windows fills them.
  if (pcbRate != NULL) {
    QStringList rgstr;
    QString strCur = SzFormatRQt(us.rProgDay, -6);
    for (i = 0; i < 4; i++) {
      FormatR(S(szT), rgrProgQt[i], -6);
      sprintf2(S(sz), "%s %s", szT, rgszProgQt[i]);
      rgstr << sz;
      if (us.rProgDay == rgrProgQt[i])
        strCur = sz;
    }
    FillComboQt(pcbRate, strCur, rgstr);
  }
  if (pcbCusp != NULL) {
    QStringList rgstr;
    QString strCur = SzFormatRQt(us.rProgCusp, -6);
    for (i = 0; i < 2; i++) {
      FormatR(S(szT), rgrProgCuspQt[i], -6);
      sprintf2(S(sz), "%s %s", szT, rgszProgCuspQt[i]);
      rgstr << sz;
      if (us.rProgCusp == rgrProgCuspQt[i])
        strCur = sz;
    }
    FillComboQt(pcbCusp, strCur, rgstr);
  }
  if (peArc != NULL)
    peArc->setText(StrSzQt(SzObjNameQt(us.objProgArc)));
  // The direction arc offers its four choices by number and name, the
  // number being what is read back, as the rate list does.
  if (pcbArcType != NULL) {
    QStringList rgstr;
    QString strCur;
    for (i = 0; i < 4; i++) {
      sprintf2(S(sz), "%d %s", i, rgszProgArcQt[i]);
      rgstr << sz;
      if (us.nProgArc == i)
        strCur = sz;
    }
    FillComboQt(pcbArcType, strCur, rgstr);
  }
  if (pcbConverse != NULL)
    pcbConverse->setChecked(us.fProgConverse != 0);

  sprintf2(S(sz), "%.3s", szMonth[FValidMon(MonT) ? MonT : 1]);
  FillComboQt(pcbMon, sz, RgstrMonthQt());
  FillComboQt(pcbDay, QString::number(DayT), RgstrDayQt());
  FillComboQt(pcbYea, QString::number(YeaT), RgstrYearQt());
  FillComboQt(pcbTim, StrTimEditQt(TimT), RgstrTimeQt());
  FillComboQt(pcbDst, SzDstEditQt(DstT), RgstrDstQt());
  FillComboQt(pcbZon, SzZoneEditQt(ZonT), RgstrZoneQt());

  // "Now" fills the date and time with the current moment.
  WireNowButtonQt(&dlg, rgbuilt, "dbPr_pn",
    pcbMon, pcbDay, pcbYea, pcbTim, pcbDst, pcbZon);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindQt(rgbuilt, "dcPrMon"));
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  // A leading "X" on the rate means "this many years per day", inverted.
  rd = us.rProgDay;
  if (pcbRate != NULL) {
    SzFieldQt(sz, pcbRate->currentText());
    i = (ChCap(sz[0]) == 'X');
    rd = RFromSz(sz + i);
    if (i != 0 && rd != 0.0)
      rd = rDayInYear / rd;
  }
  rC = pcbCusp != NULL ?
    RFromSz(BaStrQt(pcbCusp->currentText()).constData()) : us.rProgCusp;
  npO = us.objProgArc;
  if (peArc != NULL) {
    SzFieldQt(sz, peArc->text());
    npO = NParseSz(sz, pmObject);
  }
  npa = us.nProgArc;
  if (pcbArcType != NULL) {
    SzFieldQt(sz, pcbArcType->currentText());
    npa = NFromSz(sz);
  }
  mon = pcbMon != NULL ?
    NParseSz(BaStrQt(pcbMon->currentText()).constData(), pmMon) : MonT;
  day = pcbDay != NULL ?
    NParseSz(BaStrQt(pcbDay->currentText()).constData(), pmDay) : DayT;
  yea = pcbYea != NULL ?
    NParseSz(BaStrQt(pcbYea->currentText()).constData(), pmYea) : YeaT;
  tim = pcbTim != NULL ?
    RParseSz(BaStrQt(pcbTim->currentText()).constData(), pmTim) : TimT;
  dst = pcbDst != NULL ?
    RParseSz(BaStrQt(pcbDst->currentText()).constData(), pmDst) : DstT;
  zon = pcbZon != NULL ?
    RParseSz(BaStrQt(pcbZon->currentText()).constData(), pmZon) : ZonT;

  if (rd == 0.0)                { ErrorEnsureQt(&dlg, 0, "degree per day"); goto LAgain; }
  if (rC == 0.0)                { ErrorEnsureQt(&dlg, 0, "cusp move ratio"); goto LAgain; }
  if (!FValidProgArc(npO))      { ErrorEnsureQt(&dlg, npO, "solar arc planet"); goto LAgain; }
  if (!FValidProgArcType(npa))  { ErrorEnsureQt(&dlg, npa, "direction arc"); goto LAgain; }
  if (!FValidMon(mon))          { ErrorEnsureQt(&dlg, mon, "month"); goto LAgain; }
  if (!FValidYea(yea))          { ErrorEnsureQt(&dlg, yea, "year"); goto LAgain; }
  if (!FValidDay(day, mon, yea)) { ErrorEnsureQt(&dlg, day, "day"); goto LAgain; }
  if (!FValidTim(tim))          { ErrorEnsureRQt(&dlg, tim, "time"); goto LAgain; }
  if (!FValidDst(dst))          { ErrorEnsureRQt(&dlg, dst, "daylight saving"); goto LAgain; }
  if (!FValidZon(zon))          { ErrorEnsureRQt(&dlg, zon, "time zone"); goto LAgain; }

  if (pcbOn != NULL)
    us.fProgress = pcbOn->isChecked();
  us.nProgress = NRcStoreRadioQt(rgbuilt, 1, 3, 0) == 0 ? ptCast :
    (NRcStoreRadioQt(rgbuilt, 1, 3, 0) == 1 ? ptMixed : ptSolarArc);
  us.rProgDay = rd;
  us.rProgCusp = rC;
  us.objProgArc = npO;
  if (pcbRAMC != NULL)
    us.fProgRAMC = pcbRAMC->isChecked();
  us.nProgArc = npa;
  if (pcbConverse != NULL)
    us.fProgConverse = pcbConverse->isChecked();
  SetCI(ciTran, mon, day, yea, tim, dst, zon, ciDefa.lon, ciDefa.lat);
  SetProgressTarget(MonT, DayT, YeaT, TimT);
  SyncProgressMenuQt();
  RecastAndRedrawQt();
}


// Chart settings, equivalent to Windows' DlgChart: per chart type display
// options, sort orders, and a few counts.

// Aspect list sort orders. Windows keeps this in wdialog.cpp, which isn't
// compiled into the QT build.
static CONST char *rgszSortQt[asMax] = {"Power", "Orb Magnitude",
  "Orb Value", "1st Object Index", "2nd Object Index",
  "Aspect", "1st Object Position", "2nd Object Position", "Midpoint"};

// Chart Settings, transcribed from dlgChart. Two things here don't follow
// the usual shape: the star and Arabic part sort orders store a character
// code rather than an index, and the decan list folds two settings into
// one -- whether decans are listed at all, and which kind.

void ShowChartSettingsDialogQt()
{
  // The character each star sort radio stands for, dr01 through dr07.
  static CONST char rgchStarSort[] = {0, 'z', 'l', 'n', 'b', 'd', 'v'};
  // And dr08 through dr11 for Arabic parts.
  static CONST char rgchArabicSort[] = {0, 'z', 'n', 'f'};
  CONST RCFLAG rgflag[] = {
    {"dxCh_v",  0, &us.fVelocity,      fFalse},
    {"dxCh_w",  0, &us.fWheelReverse,  fFalse},
    {"dxCh_g",  0, &us.fGridConfig,    fFalse},
    {"dxCh_gm",-1, &us.fGridMidpoint,  fFalse},
    {"dxCh_a",  0, &us.fAspSummary,    fFalse},
    {"dxCh_m",  0, &us.fMidSummary,    fFalse},
    {"dxCh_ma",-1, &us.fMidAspect,     fFalse},
    {"dxCh_Z",  0, &us.fPrimeVert,     fFalse},
    {"dxCh_l", -1, &us.fSectorApprox,  fFalse},
    {"dxCh_Ky",-1, &us.fCalendarYear,  fFalse},
    {"dxCh_j",  0, &us.fInfluenceSign, fFalse},
    {"dxCh_L",  0, &us.fLatitudeCross, fFalse},
    {"dxCh_P",  0, &us.fArabicFlip,    fFalse} };
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  char sz[cchSzMax];
  int i, nw, nl, nl2, np, nn, yb;

  dlg.setWindowTitle(szTitleChart);
  RcBuildDialogQt(&dlg, rgctlChart, cctlChart, dxChart, dyChart, &rgbuilt);
  RcLoadFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));

  // us.nEphemYears is a count, but the box only asks whether it's on.
  QCheckBox *pcbEphYears = (QCheckBox *)PwRcFindQt(rgbuilt, "dxCh_Ey");
  if (pcbEphYears != NULL)
    pcbEphYears->setChecked(us.nEphemYears != 0);

  QLineEdit *peWheel = (QLineEdit *)PwRcFindQt(rgbuilt, "deCh_w");
  QLineEdit *peStep = (QLineEdit *)PwRcFindQt(rgbuilt, "deCh_L");
  QLineEdit *peDist = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deCh_L", 2);
  QLineEdit *pePart = (QLineEdit *)PwRcFindQt(rgbuilt, "deCh_P");
  QLineEdit *peCity = (QLineEdit *)PwRcFindQt(rgbuilt, "deCh_Nl");
  QLineEdit *peBio = (QLineEdit *)PwRcFindQt(rgbuilt, "deCh_Yb");
  QLineEdit *peRatio = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deCh_rc", 0);
  if (peWheel != NULL) peWheel->setText(QString::number(us.nWheelRows));
  if (peStep != NULL)  peStep->setText(QString::number(us.nAstroGraphStep));
  // With its unit, as Windows shows it; NFromSz() reads the number back.
  if (peDist != NULL)
    peDist->setText(QString::number(us.nAstroGraphDist) +
      (us.fEuroDist ? "km" : "mi"));
  if (pePart != NULL)  pePart->setText(QString::number(us.nArabicParts));
  if (peCity != NULL)  peCity->setText(QString::number(us.nAtlasList));
  if (peBio != NULL)   peBio->setText(QString::number(us.nBioday));
  if (peRatio != NULL) peRatio->setText(SzFormatRQt(us.rRatio, 6));

  QComboBox *pcbSort = (QComboBox *)PwRcFindQt(rgbuilt, "dcCh_a");
  QComboBox *pcbDecan = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dcCh_v", 3);
  if (pcbSort != NULL) {
    pcbSort->setEditable(fTrue);
    for (i = 0; i < asMax; i++)
      pcbSort->addItem(rgszSortQt[i]);
    pcbSort->setEditText(rgszSortQt[
      FBetween(us.nAspectSort, 0, asMax-1) ? us.nAspectSort : 0]);
  }
  if (pcbDecan != NULL) {
    pcbDecan->setEditable(fTrue);
    for (i = 0; i < ddMax; i++)
      pcbDecan->addItem(rgszDecan[i]);
    pcbDecan->setEditText(rgszDecan[
      us.fListDecan && FValidDecan(us.nDecanType) ? us.nDecanType : 0]);
  }

  for (i = 0; i < (int)sizeof(rgchStarSort); i++)
    if (rgchStarSort[i] == us.nStarSort)
      RcLoadRadioQt(rgbuilt, 1, (int)sizeof(rgchStarSort), i);
  for (i = 0; i < (int)sizeof(rgchArabicSort); i++)
    if (rgchArabicSort[i] == us.nArabicSort)
      RcLoadRadioQt(rgbuilt, 8, (int)sizeof(rgchArabicSort), i);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  nw = peWheel != NULL ? NFieldQt(peWheel->text()) : us.nWheelRows;
  nl = peStep != NULL ? NFieldQt(peStep->text()) : us.nAstroGraphStep;
  nl2 = us.nAstroGraphDist;
  if (peDist != NULL) {
    SzFieldQt(sz, peDist->text());
    nl2 = NFromSz(sz);
  }
  np = pePart != NULL ? NFieldQt(pePart->text()) : us.nArabicParts;
  nn = peCity != NULL ? NFieldQt(peCity->text()) : us.nAtlasList;
  yb = peBio != NULL ? NFieldQt(peBio->text()) : us.nBioday;
  if (!FValidWheel(nw))       { ErrorEnsureQt(&dlg, nw, "wheel row"); goto LAgain; }
  if (!FValidAstrograph(nl))  { ErrorEnsureQt(&dlg, nl, "astrocartography step"); goto LAgain; }
  if (nl2 < 0)                { ErrorEnsureQt(&dlg, nl2, "latitude crossing count"); goto LAgain; }
  if (!FValidPart(np))        { ErrorEnsureQt(&dlg, np, "Arabic part"); goto LAgain; }
  if (nn < 0)                 { ErrorEnsureQt(&dlg, nn, "nearest city count"); goto LAgain; }
  if (!FValidBioday(yb))      { ErrorEnsureQt(&dlg, yb, "Biorhythm days"); goto LAgain; }

  RcStoreFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));
  us.nWheelRows = nw;
  us.nAstroGraphStep = nl;
  us.nAstroGraphDist = nl2;
  us.nArabicParts = np;
  us.nAtlasList = nn;
  us.nBioday = yb;
  if (pcbEphYears != NULL)
    us.nEphemYears = pcbEphYears->isChecked();
  us.nStarSort =
    rgchStarSort[NRcStoreRadioQt(rgbuilt, 1, (int)sizeof(rgchStarSort), 0)];
  us.nArabicSort =
    rgchArabicSort[NRcStoreRadioQt(rgbuilt, 8,
    (int)sizeof(rgchArabicSort), 0)];
  if (pcbSort != NULL) {
    SzFieldQt(sz, pcbSort->currentText());
    // From 0, not 1: "Power" is entry 0, and starting past it meant the
    // sort could never be set back to Power once it had been anything
    // else. Windows' DlgChart had the same loop and has the same fix.
    for (i = 0; i < asMax; i++)
      if (FMatchSz(sz, rgszSortQt[i]))
        us.nAspectSort = i;
  }
  if (peRatio != NULL)
    us.rRatio = RFieldQt(peRatio->text());
  if (pcbDecan != NULL) {
    SzFieldQt(sz, pcbDecan->currentText());
    for (i = 0; i < ddMax; i++)
      if (FMatchSz(sz, rgszDecan[i]))
        break;
    if (i >= ddMax)
      i = 0;
    us.fListDecan = (i > ddNone);
    if (i > ddNone)
      us.nDecanType = i;
  }
  RecastAndRedrawQt();
}


// Command line entry, equivalent to Windows' DlgCommand / X11's
// CommandLineX() (xscreen.cpp): type any switch(es) Astrolog understands
// and apply them immediately, the same parser command line invocation
// uses. Simplified from CommandLineX() by not saving/restoring
// us.fLoop/is.fMult around the call -- those matter for a line that
// itself starts a new multi chart sequence, an edge case skipped here.

// Run the switches typed into the Enter Command Line box. Split out so a
// test can drive it with no modal dialog in front of it, the same reason
// COpenChartDirQt() is split out of its directory picker.
//
// cchSzLine (1020), not cchSzMax (255). Windows reads its own box with
// GetDlgItemText(hdlg, deCo, sz, cchSzLine) and comments the size --
// "Longer cchSzLine string" -- while this copied into a cchSzMax buffer
// and silently cut everything past 254 characters. Silent is the part
// that matters: FProcessCommandLine() REFUSES a line longer than its own
// buffer rather than truncating it, and says why, because half a command
// line is a different command line and not a shorter one. Truncating one
// layer above it defeated exactly that.

static flag FRunCommandLineQt(CONST QString &qsLine)
{
  char szLine[cchSzLine];
  QByteArray ba = BaStrQt(qsLine);
  flag fRet;

  strncpy(szLine, ba.constData(), cchSzLine-1);
  szLine[cchSzLine-1] = chNull;
  ciCore = ciMain;
  // A chart-type switch has to be routed back through SetChartModeQt(),
  // or gi.nMode and the Chart menu stay where the menus last put them.
  QVector<flag> rgfMode(CChartModeQt());
  SnapChartModeQt(rgfMode.data());
  // FProcessCommandLine(), which is what Windows' DlgCommand calls, and
  // not the parser underneath it: a line that is only a file name is that
  // file opened ("mychart.as" in the box loads it), the nesting guard
  // applies, and a line that fails says which line it was.
  fRet = FProcessCommandLine(szLine);
  ciMain = ciCore;
  InitColorsX();
  SyncChartModeFromFlagsQt(rgfMode.constData());
  RedoMenuQt();
  RecastAndRedrawQt();
  return fRet;
}


#ifdef QTTEST
flag FRunCommandLineTestQt(CONST char *szLine)
{
  return FRunCommandLineQt(StrSzQt(szLine));
}
#endif


void ShowCommandLineDialogQt()
{
  QDialog dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;

  dlg.setWindowTitle(szTitleCommand);
  RcBuildDialogQt(&dlg, rgctlCommand, cctlCommand, dxCommand, dyCommand,
    &rgbuilt);
  QLineEdit *peLine = (QLineEdit *)PwRcFindQt(rgbuilt, "deCo");
  // Windows' dxCo_e, applied before running the switches so a line can be
  // tried with expressions off. The box reads the inverse of the flag.
  QCheckBox *pcbExp = (QCheckBox *)PwRcFindQt(rgbuilt, "dxCo_e");
  if (pcbExp != NULL)
    pcbExp->setChecked(!us.fExpOff);
  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindQt(rgbuilt, "deCo"));
  if (dlg.exec() != QDialog::Accepted)
    return;

  // The checkbox is stored whatever the line holds, as Windows stores it:
  // unticking it and pressing OK on an empty line used to do nothing.
  if (pcbExp != NULL)
    us.fExpOff = !pcbExp->isChecked();
  if (peLine == NULL || peLine->text().trimmed().isEmpty())
    return;
  FRunCommandLineQt(peLine->text());
}


// About, equivalent to Windows' DlgAbout.

// The credits and license text Windows' dlgAbout carries, verbatim but for
// what computes the positions, which here is Prometheia before the Swiss
// Ephemeris (ShowAboutDialogQt() adds its version). Astrolog's
// license requires these notices stay with the program, so they cannot be
// trimmed to a version number.

static CONST char *rgszAboutQt[] = {
  "By Walter D. Pullen (Astara@msn.com)",
  "Astrolog Website: http://www.astrolog.org/astrolog.htm",
  "Astrolog Website mirror: http://www.magitech.com/astrolog/astrolog.htm",
  "",
#ifdef PROMETHEIA
  "Positions are computed by 'Ephemeris Prometheia' by default, licensed",
  "under the GNU GPL version 2 or later, from JPL DE441 data:",
  "https://github.com/nrvate/ephemeris-prometheia",
  "House cusps, and the positions it does not have: ephemeris",
  "databases and calculation routines are from the library",
#else
  "Main ephemeris databases and calculation routines are from the library",
#endif
  "'Swiss Ephemeris' by Astrodienst AG, subject to license for Swiss",
  "Ephemeris Free Edition at http://www.astro.com/swisseph.",
  "",
  "Windows and dialogs use Qt: https://www.qt.io - Copyright (C) The Qt",
  "Company Ltd. and contributors, under the GNU LGPL version 3.",
  "",
  "Original planetary calculation formulas were converted from",
  "routines by James Neely, as listed in 'Manual of Computer Programming",
  "for Astrologers' by Michael Erlewine, available from Matrix Software.",
  "",
  "Atlas list of city locations from GeoNames: https://www.geonames.org/",
  "Timezone and Daylight Saving Time date changes converted from",
  "TZ database: https://data.iana.org/time-zones/tz-link.html",
  "PostScript graphics routines by Brian D. Willoughby.",
  "",
  "IMPORTANT: Astrolog is free software. You can distribute and/or modify",
  "it under the terms of the GNU General Public License, as described at",
  "http://www.gnu.org and in the license.htm file included with the",
  "program. Astrolog is distributed without any warranty expressed or",
  "implied of any kind. These license and copyright notices must not be",
  "changed or removed by any user or editor of the program.",
  "",
  "Special thanks to all those unmentioned, seen and",
  "unseen, who have pointed out problems, suggested",
  "features, and sent many positive vibes! :-)" };

void ShowAboutDialogQt()
{
  QDialog dlg(gi.qwind);
  int i;

  dlg.setWindowTitle("About Astrolog");
  QVBoxLayout *playout = new QVBoxLayout(&dlg);
  // Windows' first two lines say "for <arch> Windows". This build says
  // only which interface it is: the same Qt binary now ships on Linux,
  // Windows and macOS, so naming a platform here was wrong on two of
  // them -- the Windows package said "for Linux (Qt)".
  QLabel *plabelVer = new QLabel(
    QString("%1 version %2 (Qt)%3").arg(szAppName, szVersionQt,
    szVersionGit[0] ? QString(" [%1]").arg(szVersionGit) : QString()));
  QFont fontBold = plabelVer->font();
  fontBold.setBold(true);
  plabelVer->setFont(fontBold);
  playout->addWidget(plabelVer);
  playout->addWidget(new QLabel(QString("Released %1").arg(szDateCore)));
#ifdef PROMETHEIA
  {
    QLabel *plabelProm = new QLabel(QString("Ephemeris Prometheia %1, built "
      "into this program").arg(QString::fromLatin1(SzEphPromVersion())));
    plabelProm->setObjectName("PrometheiaLibrary");
    plabelProm->setTextFormat(Qt::PlainText);
    plabelProm->setTextInteractionFlags(Qt::TextSelectableByMouse);
    playout->addWidget(plabelProm);
  }
#endif
#ifdef SWISS
  // Which Swiss Ephemeris computed the charts, and from where, so a bug
  // report can say. The library names the file its code is in through
  // dladdr(), which for code in the executable is argv[0] -- relative, or a
  // bare name off PATH -- so when that is this executable, as in every build
  // here, the line names it by its absolute path instead.
  {
    // +1: a path of AS_MAXCH bytes is terminated at s[AS_MAXCH].
    char szVer[AS_MAXCH], szLib[AS_MAXCH + 1];
    swe_version(szVer);
    swe_get_library_path(szLib);
    QString strLib = QString::fromLocal8Bit(szLib),
      strExe = QCoreApplication::applicationFilePath(),
      strSwe = QString("Swiss Ephemeris %1").arg(QString::fromLatin1(szVer)),
      strCanon = QFileInfo(strExe).canonicalFilePath();
    if (!strCanon.isEmpty() && QFileInfo(strLib).canonicalFilePath() ==
      strCanon)
      strSwe += ", built into " + QDir::toNativeSeparators(strExe);
    else if (!strLib.isEmpty())
      strSwe += ", from " + QDir::toNativeSeparators(strLib);
    QLabel *plabelSwe = new QLabel(strSwe);
    // Named so a test finds it: the credits say "Swiss Ephemeris" too.
    plabelSwe->setObjectName("SwissLibrary");
    plabelSwe->setTextFormat(Qt::PlainText);
    plabelSwe->setTextInteractionFlags(Qt::TextSelectableByMouse);
    playout->addWidget(plabelSwe);
  }
#endif
#ifdef EPHEM
  // The backend's one quiet status line (plan §7): address, state, and
  // the server's version from WELCOME -- empty when the backend is not
  // the selected one, in which case nothing shows at all.
  {
    char szStatus[cchSzMax];
    SzEphSrvStatusQt(szStatus, sizeof(szStatus));
    if (szStatus[0]) {
      QLabel *plabelSrv = new QLabel(QString::fromUtf8(szStatus));
      plabelSrv->setTextFormat(Qt::PlainText);
      plabelSrv->setTextInteractionFlags(Qt::TextBrowserInteraction);
      playout->addSpacing(8);
      playout->addWidget(plabelSrv);
    }
  }
#endif
  playout->addSpacing(8);
  // The credits scroll, for with a large menu font they are taller than the
  // screen; PrepareDialogQt() gives them their whole size where it fits.
  QScrollArea *psa = new QScrollArea();
  QWidget *pwBody = new QWidget();
  QVBoxLayout *playoutBody = new QVBoxLayout(pwBody);
  playoutBody->setContentsMargins(0, 0, 0, 0);
  psa->setFrameShape(QFrame::NoFrame);
  psa->setWidget(pwBody);
  psa->setWidgetResizable(true);
  for (i = 0; i < (int)(sizeof(rgszAboutQt)/sizeof(char *)); i++) {
    if (!*rgszAboutQt[i]) {
      playoutBody->addSpacing(6);
      continue;
    }
    QLabel *plabel = new QLabel(rgszAboutQt[i]);
    // Makes the URLs clickable, and lets the text be selected and copied.
    plabel->setTextFormat(Qt::PlainText);
    plabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
    plabel->setOpenExternalLinks(true);
    playoutBody->addWidget(plabel);
  }
  playout->addWidget(psa);
  playout->addSpacing(8);
  QDialogButtonBox *pbuttons = new QDialogButtonBox(QDialogButtonBox::Ok);
  // The id every resource dialog's OK carries as its object name (the
  // dialog builder names each control after its id), so a caller finds this
  // one the same way: by name, not by a label that can change.
  pbuttons->button(QDialogButtonBox::Ok)->setObjectName("IDOK");
  playout->addWidget(pbuttons);
  QObject::connect(pbuttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  PrepareDialogQt(&dlg);
  dlg.exec();
}


// Aspect settings, equivalent to Windows' DlgAspect: per aspect maximum
// orb, exact angle, influence, color, and restriction, for all cAspect
// aspects.

// Aspect Settings, transcribed from dlgAspect. The checkbox is the
// aspect's name and means *restricted*, as on Windows: checked hides it.

void ShowAspectDialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QVector<QCheckBox *> rgpcbRes;
  QVector<QLineEdit *> rgpeOrb, rgpeAngle, rgpeInf;
  QVector<QComboBox *> rgpcbColor;
  int i;

  dlg.setWindowTitle(szTitleAspect);
  RcBuildDialogQt(&dlg, rgctlAspect, cctlAspect, dxAspect, dyAspect,
    &rgbuilt);
  rgpcbRes.resize(cAspect+1); rgpeOrb.resize(cAspect+1);
  rgpeAngle.resize(cAspect+1); rgpeInf.resize(cAspect+1);
  rgpcbColor.resize(cAspect+1);
  for (i = 1; i <= cAspect; i++) {
    rgpcbRes[i] = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxa", i);
    rgpeOrb[i] = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deo", i);
    rgpeAngle[i] = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dea", i);
    rgpeInf[i] = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dei", i);
    rgpcbColor[i] = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dck", i);
    if (rgpcbRes[i] != NULL)
      rgpcbRes[i]->setChecked(ignorea[ASPT(i)] != 0);
    if (rgpeOrb[i] != NULL)
      rgpeOrb[i]->setText(SzFormatRQt(rAspOrb[ASPT(i)], -6));
    if (rgpeAngle[i] != NULL)
      rgpeAngle[i]->setText(SzFormatRQt(rAspAngle[ASPT(i)], -6));
    if (rgpeInf[i] != NULL)
      rgpeInf[i]->setText(SzFormatRQt(rAspInf[ASPT(i)], 2));
    FillColorComboQt(rgpcbColor[i], kAspA[ASPT(i)], 0);
  }

  // Restrict All, Unrestrict All, and Toggle Majors, which covers the
  // first five (wdialog.cpp:1380).
  struct { int nIdx, nAction, hi; } rgact[] =
    {{0, resSet, cAspect}, {1, resClear, cAspect}, {-1, resToggle, 5}};
  for (i = 0; i < 3; i++) {
    QPushButton *ppb = (QPushButton *)(rgact[i].nIdx >= 0 ?
      PwRcFindIdxQt(rgbuilt, "dbAs_RA", rgact[i].nIdx) :
      PwRcFindQt(rgbuilt, "dbAs_RA"));
    if (ppb == NULL)
      continue;
    int nAction = rgact[i].nAction, hi = rgact[i].hi;
    QObject::connect(ppb, &QPushButton::clicked, &dlg,
      [&rgpcbRes, nAction, hi]() {
        for (int j = 1; j <= hi; j++) {
          if (rgpcbRes[j] == NULL)
            continue;
          switch (nAction) {
          case resSet:    rgpcbRes[j]->setChecked(fTrue);  break;
          case resClear:  rgpcbRes[j]->setChecked(fFalse); break;
          case resToggle: rgpcbRes[j]->setChecked(!rgpcbRes[j]->isChecked());
            break;
          }
        }
      });
  }

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  // Windows validates every row BEFORE storing any of them -- its
  // "for (j = 0; j <= 1; j++)" two-pass loop (wdialog.cpp:1426) -- so one
  // bad value refuses the dialog instead of half-applying it. This stored
  // straight through.
  //
  // The colour is the one that matters beyond tidiness. KvFromKi() is
  // "ki >= 0 ? rgbbmp[ki] : -ki" and rgbbmp[] holds cColor2 entries, so a
  // number typed into a colour box is an unbounded index into it on every
  // redraw. Same shape as the telescope planet field, and Windows guards
  // it in all four of these dialogs with the validator each range wants.
  for (i = 1; i <= cAspect; i++) {
    real rOrb, rAng;
    int kT;

    if (rgpcbRes[i] == NULL)
      continue;
    rOrb = RFieldQt(rgpeOrb[i]->text());
    rAng = RFieldQt(rgpeAngle[i]->text());
    kT = NColorFromComboQt(rgpcbColor[i]);
    if (!FBetween(rOrb, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rOrb, "orb"); goto LAgain; }
    if (!FBetween(rAng, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rAng, "angle"); goto LAgain; }
    if (!FValidColorA(kT))
      { ErrorEnsureQt(&dlg, kT, "color"); goto LAgain; }
  }
  for (i = 1; i <= cAspect; i++) {
    if (rgpcbRes[i] == NULL)
      continue;
    ignorea[ASPT(i)] = rgpcbRes[i]->isChecked();
    rAspOrb[ASPT(i)] = RFieldQt(rgpeOrb[i]->text());
    rAspAngle[ASPT(i)] = RFieldQt(rgpeAngle[i]->text());
    rAspInf[ASPT(i)] = RFieldQt(rgpeInf[i]->text());
    kAspA[ASPT(i)] = NColorFromComboQt(rgpcbColor[i]);
  }
  AdjustAspectCount();
  RecastAndRedrawQt();
}


// Colors, transcribed from dlgColor. The palette slots are dck00 through
// dck15, the elements dce0 through dce3, the seven rays dcr1 through dcr7,
// and the two loose lists along the bottom dca1 (scribble) and dca2
// (corners).
//
// The palette slots are named for the color they nominally represent, but
// each one maps through ikPalette[] to an entry in either kMainA[] or
// kRainbowA[] -- the dialog remaps which actual color each slot renders
// as, so the label and the current value need not agree.

void ShowColorDialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QComboBox *rgpcbPalette[cColor];
  QComboBox *rgpcbElem[cElem];
  QComboBox *rgpcbRay[cRay+1];
  int i, j;

  dlg.setWindowTitle(szTitleColor);
  RcBuildDialogQt(&dlg, rgctlColor, cctlColor, dxColor, dyColor, &rgbuilt);
  for (i = 0; i < cColor; i++) {
    j = ikPalette[i];
    rgpcbPalette[i] = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dck", i);
    FillColorComboQt(rgpcbPalette[i],
      j <= 0 ? kMainA[-j] : kRainbowA[j], 0);
  }
  for (i = 0; i < cElem; i++) {
    rgpcbElem[i] = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dce", i);
    FillColorComboQt(rgpcbElem[i], kElemA[i], 0);
  }
  for (i = 1; i <= cRay; i++) {
    rgpcbRay[i] = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dcr", i);
    FillColorComboQt(rgpcbRay[i], kRayA[RAYT(i)], 0);
  }
  QComboBox *pcbPen = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dca", 1);
  QComboBox *pcbDeca = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dca", 2);
  FillColorComboQt(pcbPen, gi.kiPen, 0);
  FillColorComboQt(pcbDeca, gs.kiDeca, 4);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  // Validate everything before writing anything, so a single bad entry
  // can't leave the palette half updated -- and with the dialog still
  // up and the field named, as Windows' DlgColor does.
  int rgkPalette[cColor], rgkElem[cElem], rgkRay[cRay+1], kPen, kDeca;

LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  for (i = 0; i < cColor; i++) {
    rgkPalette[i] = NColorFromComboQt(rgpcbPalette[i]);
    if (!FValidColorA(rgkPalette[i]))
      { ErrorEnsureQt(&dlg, rgkPalette[i], "palette color"); goto LAgain; }
  }
  for (i = 0; i < cElem; i++) {
    rgkElem[i] = NColorFromComboQt(rgpcbElem[i]);
    if (!FValidColorA(rgkElem[i]))
      { ErrorEnsureQt(&dlg, rgkElem[i], "element color"); goto LAgain; }
  }
  for (i = 1; i <= cRay; i++) {
    rgkRay[i] = NColorFromComboQt(rgpcbRay[i]);
    if (!FValidColorA(rgkRay[i]))
      { ErrorEnsureQt(&dlg, rgkRay[i], "ray color"); goto LAgain; }
  }
  kPen = NColorFromComboQt(pcbPen);
  if (!FValidColorA(kPen))
    { ErrorEnsureQt(&dlg, kPen, "scribble color"); goto LAgain; }
  kDeca = NColorFromComboQt(pcbDeca);
  if (!(FValidColorA(kDeca) || kDeca == kMax))
    { ErrorEnsureQt(&dlg, kDeca, "wheel corner color"); goto LAgain; }

  for (i = 0; i < cColor; i++) {
    j = ikPalette[i];
    if (j <= 0)
      kMainA[-j] = rgkPalette[i];
    else
      kRainbowA[j] = rgkPalette[i];
  }
  for (i = 0; i < cElem; i++)
    kElemA[i] = rgkElem[i];
  for (i = 1; i <= cRay; i++)
    kRayA[RAYT(i)] = rgkRay[i];
  gi.kiPen = kPen;
  gs.kiDeca = kDeca;
  InitColorsX();
  RedrawQt();
}


// Object display, equivalent to Windows' DlgObject: per object maximum orb,
// orb addition, and color, for the core planets and angles (object indices
// 0 through oCore).

// Objects, transcribed from dlgObject. The orb, add and influence fields
// are deoNN/deaNN/deiNN and the color list dckNN, all numbered from one
// over the object range, so they load and store by index.

// Relabel one Object Settings row when the user has renamed that slot.
// The row labels shared IDC_STATIC until now, so not one of them could be
// addressed by name; they carry dno01.. like every other indexed control
// in these dialogs. Unlike the restriction checkboxes there is no
// mnemonic at stake -- an LTEXT row label never had one -- but the
// FObjDispCustom() guard is kept all the same, so a stock row shows the
// resource's spelling ("Pallas Athena", "Part of Fortune") rather than
// szObjName[]'s shorter one.

static void RcLabelObjRowQt(CONST QVector<RCBUILT> &rgbuilt, int nIdx,
  int iobj)
{
  QLabel *plab;

  if (!FObjDispCustom(iobj))
    return;
  plab = (QLabel *)PwRcFindIdxQt(rgbuilt, "dno", nIdx);
  if (plab != NULL)
    plab->setText(StrSzQt(szObjDisp[iobj]));
}


void ShowObjectDialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QLineEdit *rgpeOrb[oCore+1], *rgpeAdd[oCore+1], *rgpeInf[oCore+1];
  QComboBox *rgpcbColor[oCore+1];
  int i;

  dlg.setWindowTitle(szTitleObject);
  RcBuildDialogQt(&dlg, rgctlObject, cctlObject, dxObject, dyObject,
    &rgbuilt);
  for (i = 0; i <= oCore; i++) {
    rgpeOrb[i] = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deo", i+1);
    rgpeAdd[i] = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dea", i+1);
    rgpeInf[i] = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dei", i+1);
    // The color lists are numbered from dck00, unlike the edit fields
    // which start at 01, so this index is the object number itself.
    rgpcbColor[i] = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dck", i);
    if (rgpeOrb[i] != NULL)
      rgpeOrb[i]->setText(SzFormatRQt(rgobjset[i].orb, -2));
    if (rgpeAdd[i] != NULL)
      rgpeAdd[i]->setText(SzFormatRQt(rgobjset[i].add, -1));
    if (rgpeInf[i] != NULL)
      rgpeInf[i]->setText(SzFormatRQt(rgobjset[i].inf, -2));
    FillColorComboQt(rgpcbColor[i], rgobjset[i].kolor, 1);
    RcLabelObjRowQt(rgbuilt, i+1, i);
  }
  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  // Windows validates every row BEFORE storing any of them -- its
  // "for (j = 0; j <= 1; j++)" two-pass loop (wdialog.cpp:1480) -- so one
  // bad value refuses the dialog instead of half-applying it. This stored
  // straight through.
  //
  // The colour is the one that matters beyond tidiness. KvFromKi() is
  // "ki >= 0 ? rgbbmp[ki] : -ki" and rgbbmp[] holds cColor2 entries, so a
  // number typed into a colour box is an unbounded index into it on every
  // redraw. Same shape as the telescope planet field, and Windows guards
  // it in all four of these dialogs with the validator each range wants.
  for (i = 0; i <= oCore; i++) {
    real rOrb, rAdd;
    int kT;

    if (rgpeOrb[i] == NULL)
      continue;
    rOrb = RFieldQt(rgpeOrb[i]->text());
    rAdd = RFieldQt(rgpeAdd[i]->text());
    kT = NColorFromComboQt(rgpcbColor[i]);
    if (!FBetween(rOrb, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rOrb, "max orb"); goto LAgain; }
    if (!FBetween(rAdd, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rAdd, "orb addition"); goto LAgain; }
    if (!FValidColor2A(kT))
      { ErrorEnsureQt(&dlg, kT, "color"); goto LAgain; }
  }
  for (i = 0; i <= oCore; i++) {
    if (rgpeOrb[i] == NULL)
      continue;
    rgobjset[i].orb = RFieldQt(rgpeOrb[i]->text());
    rgobjset[i].add = RFieldQt(rgpeAdd[i]->text());
    rgobjset[i].inf = RFieldQt(rgpeInf[i]->text());
    rgobjset[i].kolor = NColorFromComboQt(rgpcbColor[i]);
  }
  RecastAndRedrawQt();
}


// More Object Settings, equivalent to Windows' DlgObject2: extends
// ShowObjectDialogQt() to the object range beyond the core planets (cusps
// through dwarf planets), plus one extra row applying to all fixed stars
// collectively, matching how Windows treats that whole range as a single
// "stars" row instead of listing each star.

void ShowObject2DialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QVector<int> rgi;
  QVector<QLineEdit *> rgpeOrb, rgpeAdd, rgpeInf;
  QVector<QComboBox *> rgpcbColor;
  int i0, i, j = 0;

  dlg.setWindowTitle(szTitleObject2);
  RcBuildDialogQt(&dlg, rgctlObject2, cctlObject2, dxObject2, dyObject2,
    &rgbuilt);
  for (i0 = oAsc; i0 <= dwarfHi+1; i0++) {
    i = (i0 <= dwarfHi ? i0 : starLo);
    rgi.append(i);
    QLineEdit *peOrb = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deo", j+1);
    QLineEdit *peAdd = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dea", j+1);
    QLineEdit *peInf = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dei", j+1);
    QComboBox *pcbColor = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dck", j);
    if (peOrb != NULL)
      peOrb->setText(SzFormatRQt(rgobjset[i].orb, -2));
    if (peAdd != NULL)
      peAdd->setText(SzFormatRQt(rgobjset[i].add, -1));
    if (peInf != NULL)
      peInf->setText(SzFormatRQt(rgobjset[i].inf, -2));
    // Windows widens the color list by one on the collective stars row.
    FillColorComboQt(pcbColor, rgobjset[i].kolor, 1 + (i == starLo));
    // i0 > dwarfHi is the aggregate "Fixed Stars" row, which stands for
    // the whole star range rather than for one object, so it keeps the
    // resource's label.
    if (i0 <= dwarfHi)
      RcLabelObjRowQt(rgbuilt, j+1, i);
    rgpeOrb.append(peOrb); rgpeAdd.append(peAdd);
    rgpeInf.append(peInf); rgpcbColor.append(pcbColor);
    j++;
  }
  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  // Windows validates every row BEFORE storing any of them -- its
  // "for (j = 0; j <= 1; j++)" two-pass loop (wdialog.cpp:1540) -- so one
  // bad value refuses the dialog instead of half-applying it. This stored
  // straight through.
  //
  // The colour is the one that matters beyond tidiness. KvFromKi() is
  // "ki >= 0 ? rgbbmp[ki] : -ki" and rgbbmp[] holds cColor2 entries, so a
  // number typed into a colour box is an unbounded index into it on every
  // redraw. Same shape as the telescope planet field, and Windows guards
  // it in all four of these dialogs with the validator each range wants.
  for (j = 0; j < rgi.size(); j++) {
    real rOrb, rAdd;
    int kT;

    if (rgpeOrb[j] == NULL)
      continue;
    i = rgi[j];
    rOrb = RFieldQt(rgpeOrb[j]->text());
    rAdd = RFieldQt(rgpeAdd[j]->text());
    kT = NColorFromComboQt(rgpcbColor[j]);
    if (!FBetween(rOrb, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rOrb, "max orb"); goto LAgain; }
    if (!FBetween(rAdd, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rAdd, "orb addition"); goto LAgain; }
    // The stars row takes kStar as well, which the ranges before it do
    // not; Windows picks the validator the same way.
    if (!(i < starLo ? FValidColor2A(kT) : FValidColorSA(kT)))
      { ErrorEnsureQt(&dlg, kT, "color"); goto LAgain; }
  }
  for (j = 0; j < rgi.size(); j++) {
    if (rgpeOrb[j] == NULL)
      continue;
    i = rgi[j];
    rgobjset[i].orb = RFieldQt(rgpeOrb[j]->text());
    rgobjset[i].add = RFieldQt(rgpeAdd[j]->text());
    rgobjset[i].inf = RFieldQt(rgpeInf[j]->text());
    rgobjset[i].kolor = NColorFromComboQt(rgpcbColor[j]);
  }
  RecastAndRedrawQt();
}


// Calculation settings, equivalent to Windows' DlgCalc: zodiac offset,
// house system, central planet, harmonic/dwad chart factors, and a grab
// bag of position calculation toggles. The ephemeris source itself moved
// to the Ephemeris Settings dialog (EPHEMERIS_PLUGINS_PLAN.md 5.4), which
// is where its method combo and the server address and token went.

// Calculation Settings, transcribed from dlgCalc. The checkbox mapping
// again comes from Windows' own DlgCalc handler.

void ShowCalcDialogQt()
{
  CONST RCFLAG rgflag[] = {
    {"dxSe_Yh", -1, &us.fBarycenter,  fFalse},
    {"dxSe_Yn", -1, &us.fTrueNode,    fFalse},
    {"dxSe_Yc",  0, &us.fHouseAngle,  fFalse},
    {"dxSe_Yf", -1, &us.fRefract,     fFalse},
    {"dxSe_ys", -1, &us.fSidereal2,   fFalse},
    {"dxSe_Yn",  0, &us.fNoNutation,  fFalse},
    {"dxSe_",   10, &us.fSolarWhole,  fFalse},
    {"dxSe_sr",  0, &us.fEquator2,    fFalse},
    {"dxSe_sr", -1, &us.fEquator,     fFalse},
    {"dxSe_yt", -1, &us.fTruePos,     fFalse},
    {"dxSe_yv", -1, &us.fTopoPos,     fFalse},
    {"dxSe_A",   3, &us.fAspect3D,    fFalse},
    {"dxSe_Ap", -1, &us.fAspectLat,   fFalse},
    {"dxSe_c",   3, &us.fHouse3D,     fFalse} };
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  char sz[cchSzMax];
  int i, nc, nh, n4, n1;
  real rs, rx;

  dlg.setWindowTitle(szTitleCalc);
  RcBuildDialogQt(&dlg, rgctlCalc, cctlCalc, dxCalc, dyCalc, &rgbuilt);
  RcLoadFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));

  // The ayanamsa and house system are editable combos, as on Windows, so a
  // value can be typed as well as picked.
  QComboBox *pcbAyan = (QComboBox *)PwRcFindQt(rgbuilt, "dcSe_s");
  QComboBox *pcbHouse = (QComboBox *)PwRcFindQt(rgbuilt, "dcSe_c");
  if (pcbAyan != NULL) {
    // The list offers the named ayanamsas with their offsets, and the
    // field itself takes a raw number, exactly as Windows fills it.
    pcbAyan->setEditable(fTrue);
    QString strCur = SzFormatRQt(us.rZodiacOffset, 6);
    for (i = 0; *rgZodiacOffset[i].sz; i++) {
      QString str = SzFormatRQt(rgZodiacOffset[i].r, 6) + " " +
        rgZodiacOffset[i].sz;
      pcbAyan->addItem(str);
      if (us.rZodiacOffset == rgZodiacOffset[i].r)
        strCur = str;
    }
    pcbAyan->setEditText(strCur);
  }
  if (pcbHouse != NULL) {
    pcbHouse->setEditable(fTrue);
    for (i = 0; i < cSystem; i++)
      pcbHouse->addItem(szSystem[i]);
    pcbHouse->setEditText(szSystem[
      FBetween(us.nHouseSystem, 0, cSystem-1) ? us.nHouseSystem : 0]);
  }

  QLineEdit *peCentral = (QLineEdit *)PwRcFindQt(rgbuilt, "deSe_h");
  QLineEdit *peHarmonic = (QLineEdit *)PwRcFindQt(rgbuilt, "deSe_x");
  QLineEdit *peDwad = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deSe_", 4);
  QLineEdit *peSolar = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deSe_", 1);
  if (peCentral != NULL)
    peCentral->setText(StrSzQt(SzObjNameQt(us.objCenter)));
  if (peHarmonic != NULL)
    peHarmonic->setText(SzFormatRQt(us.rHarmonic, -6));
  if (peDwad != NULL)
    peDwad->setText(QString::number(us.nDwad));
  if (peSolar != NULL)
    peSolar->setText(StrSzQt(SzObjNameQt(us.objOnAsc == 0 ? oSun :
      NAbs(us.objOnAsc)-1)));

  // dr01..dr03 pick what sits on the Ascendant; dr04..dr06 the 3D house
  // frame of reference.
  RcLoadRadioQt(rgbuilt, 1, 3,
    us.objOnAsc == 0 ? 0 : (us.objOnAsc > 0 ? 1 : 2));
  RcLoadRadioQt(rgbuilt, 4, 3, us.nHouse3D - 1);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  rs = us.rZodiacOffset; nc = us.nHouseSystem; nh = us.objCenter;
  rx = us.rHarmonic; n4 = us.nDwad; n1 = oSun;
  if (pcbAyan != NULL)
    rs = RFromSz(BaStrQt(pcbAyan->currentText()).constData());
  if (pcbHouse != NULL) {
    SzFieldQt(sz, pcbHouse->currentText());
    nc = NParseSz(sz, pmSystem);
  }
  if (peCentral != NULL) {
    SzFieldQt(sz, peCentral->text());
    nh = NParseSz(sz, pmObject);
  }
  if (peHarmonic != NULL) {
    // A leading "D" means the field gives a divisor, not a multiplier.
    SzFieldQt(sz, peHarmonic->text());
    i = (ChCap(sz[0]) == 'D');
    rx = RFromSz(sz + i);
    if (i != 0 && rx != 0.0)
      rx = rDegMax / rx;
  }
  if (peDwad != NULL)
    n4 = NFieldQt(peDwad->text());
  if (peSolar != NULL) {
    SzFieldQt(sz, peSolar->text());
    n1 = NParseSz(sz, pmObject);
  }
  if (!FValidOffset(rs))      { ErrorEnsureRQt(&dlg, rs, "zodiac offset"); goto LAgain; }
  if (!FValidSystem(nc))      { ErrorEnsureQt(&dlg, nc, "house system"); goto LAgain; }
  if (!FValidCenter(nh))      { ErrorEnsureQt(&dlg, nh, "central planet"); goto LAgain; }
  if (!FValidHarmonic(rx))    { ErrorEnsureRQt(&dlg, rx, "harmonic factor"); goto LAgain; }
  if (!FValidDwad(n4))        { ErrorEnsureQt(&dlg, n4, "dwad nesting"); goto LAgain; }
  if (!FItem(n1))             { ErrorEnsureQt(&dlg, n1, "Solar chart planet"); goto LAgain; }

  us.rZodiacOffset = rs;
  us.nHouseSystem = nc;
  SetCentric(nh);
  us.rHarmonic = rx;
  us.nDwad = n4;
  RcStoreFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));
  i = NRcStoreRadioQt(rgbuilt, 1, 3, 0);
  us.objOnAsc = (i == 0 ? 0 : (i == 1 ? n1+1 : -n1-1));
  us.nHouse3D = NRcStoreRadioQt(rgbuilt, 4, 3, us.nHouse3D - 1) + 1;
  SyncHouseSetMenuQt();
  SyncHelioMenuQt();
  RecastAndRedrawQt();
}


// The ephemeris settings dialog (EPHEMERIS_PLUGINS_PLAN.md 5.4), equivalent
// to Windows' DlgEphem: pick ONE ephemeris, set it up, and Test that it
// works. The list is rgephsrc[] at runtime, so a build with a plugin this
// one predates shows the extra row with nothing edited, and a source a
// build did not compile is listed with the reason it gives.
//
// There is no fallback order here any more. It was a comma-separated
// text field beside the list, both editing the one -bE setting, and it
// answered a question nobody using the dialog has: which ephemeris do I
// use, and does it work? A chain is still a -bE spelling for a settings
// file that wants one; OK here writes the one source picked.

// The rows are CEphDialogRowsOf()'s -- the picked source's search folder
// when it searches the -Yi folders, then its own parameters from the
// generated table -- so this file names no parameter at all. Five: the
// folder and Prometheia's four files.
#define cEphParamRowQt 5

extern void EphSrvFinalizeQt();
extern flag FEphSrvUrlQt(CONST QString &, QString *);


// Ephemeris Settings, transcribed from dlgEphem.

#ifdef PROMETHEIA
// Ephemeris Settings' Debug window, on the Prometheia page: everything the
// program knows about the engine -- the library, the files it opened and
// the years they answer, where a file name is looked for, the chain and
// what each source in it has answered, the Delta T, and statistics of the
// engine's work, down to the last cast object by object -- as text, live,
// that can be copied into a bug report. The report is SzEphPromDebug()
// (ephprom.cpp); this is its window. One at a time: Debug on a window
// already open brings it forward.
//
// It outlives the dialog that opened it. Opened while Ephemeris Settings
// is up, it is that dialog's child, the only kind of window a modal dialog
// lets the user touch; when the dialog closes, it moves to the main
// window (ShowEphemDialogQt()) and stays, refreshing while charts are cast
// -- which is when its numbers move.
QString StrConsoleFontQt(void);
static QPointer<QDialog> pdlgPromDebugQt;

static void ShowPromDebugQt(QWidget *pwParent)
{
  if (!pdlgPromDebugQt.isNull()) {
    // Left open by an earlier visit to this dialog, it belongs to the main
    // window, and this dialog blocks it there: it moves to this one.
    if (pdlgPromDebugQt->parentWidget() != pwParent) {
      QRect rc = pdlgPromDebugQt->geometry();
      pdlgPromDebugQt->setParent(pwParent, Qt::Window);
      pdlgPromDebugQt->setGeometry(rc);
    }
    pdlgPromDebugQt->show();
    pdlgPromDebugQt->raise();
    pdlgPromDebugQt->activateWindow();
    return;
  }
  QDialog *pdlg = new QDialog(pwParent, Qt::Window);
  pdlgPromDebugQt = pdlg;
  pdlg->setAttribute(Qt::WA_DeleteOnClose);
  pdlg->setObjectName("PromDebugQt");
  pdlg->setWindowTitle("Ephemeris Prometheia - Debug");

  QVBoxLayout *pvl = new QVBoxLayout(pdlg);
  QPlainTextEdit *pte = new QPlainTextEdit(pdlg);
  pte->setObjectName("PromDebugText");
  pte->setReadOnly(fTrue);
  pte->setLineWrapMode(QPlainTextEdit::NoWrap);
  // The console font, which text charts are drawn in: the report is laid
  // out in columns like one.
  QFont font(StrConsoleFontQt().isEmpty() ? QString("Liberation Mono") :
    StrConsoleFontQt());
  font.setStyleHint(QFont::Monospace);
  font.setFixedPitch(fTrue);
  font.setPointSize(Max(QApplication::font().pointSize(), 8));
  pte->setFont(font);
  pvl->addWidget(pte);

  QHBoxLayout *phl = new QHBoxLayout();
  QPushButton *ppbRefresh = new QPushButton("&Refresh", pdlg);
  QCheckBox *pcbLive = new QCheckBox("&Live, every second", pdlg);
  QPushButton *ppbCopy = new QPushButton("&Copy", pdlg);
  QPushButton *ppbReset = new QPushButton("Re&set Statistics", pdlg);
  QPushButton *ppbClose = new QPushButton("Close", pdlg);
  ppbRefresh->setObjectName("PromDebugRefresh");
  pcbLive->setObjectName("PromDebugLive");
  ppbCopy->setObjectName("PromDebugCopy");
  ppbReset->setObjectName("PromDebugReset");
  pcbLive->setChecked(fTrue);
  phl->addWidget(ppbRefresh);
  phl->addWidget(pcbLive);
  phl->addStretch(1);
  phl->addWidget(ppbCopy);
  phl->addWidget(ppbReset);
  phl->addWidget(ppbClose);
  pvl->addLayout(phl);

  // Refreshed in place: where the reader had scrolled to stays put, and
  // an unchanged report is not set again, so a selection survives.
  auto Refresh = [pte]() {
    QString str = QString::fromUtf8(SzEphPromDebug());
    if (str == pte->toPlainText())
      return;
    int yScroll = pte->verticalScrollBar()->value(),
      xScroll = pte->horizontalScrollBar()->value();
    pte->setPlainText(str);
    pte->verticalScrollBar()->setValue(yScroll);
    pte->horizontalScrollBar()->setValue(xScroll);
  };
  QTimer *ptim = new QTimer(pdlg);
  ptim->setInterval(1000);
  QObject::connect(ptim, &QTimer::timeout, pdlg, [=]() {
    if (pcbLive->isChecked())
      Refresh();
  });
  QObject::connect(ppbRefresh, &QPushButton::clicked, pdlg, Refresh);
  QObject::connect(ppbCopy, &QPushButton::clicked, pdlg, [pte]() {
    QApplication::clipboard()->setText(pte->toPlainText());
  });
  QObject::connect(ppbReset, &QPushButton::clicked, pdlg, [=]() {
    EphPromDebugReset();
    EphSrcTallyReset();
    Refresh();
  });
  QObject::connect(ppbClose, &QPushButton::clicked, pdlg, &QDialog::close);

  Refresh();
  // Wide enough for the widest table, the last cast's, and tall enough to
  // read most of the report without scrolling.
  QFontMetrics fm(font);
  pdlg->resize(fm.horizontalAdvance(QChar('M')) * 112 + 40,
    Min(fm.height() * 48 + 80, 900));
  pdlg->show();
  ptim->start();
}
#endif


void ShowEphemDialogQt()
{
  QDialog dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QLineEdit *rgpeRow[cEphParamRowQt];
  QLabel *rgplRow[cEphParamRowQt];
  QPushButton *rgppbRow[cEphParamRowQt];
  int rgiepRow[cEphParamRowQt], cRow = 0;
  // Every setting the dialog can show, as typed -- the source parameters
  // and, at iepRowPath, the search folder -- so looking at another source
  // and coming back keeps what was typed, and OK writes them all.
  QString rgstrVal[cEphParam + 1];
  QString strKey;   // The picked source's key; empty when none is.
  char sz[cchSzMax], szHead[cchSzDef], szWhy[cchSzDef];
  int i, nTick = 0;
  flag fHold = fFalse, fTested = fFalse;

  dlg.setWindowTitle(szTitleEphem);
  RcBuildDialogQt(&dlg, rgctlEphem, cctlEphem, dxEphem, dyEphem, &rgbuilt);
  QListWidget *plist = (QListWidget *)PwRcFindQt(rgbuilt, "dlEp_src");
  QLabel *plDesc = (QLabel *)PwRcFindQt(rgbuilt, "dsEp_ds");
  QLabel *plStatus = (QLabel *)PwRcFindQt(rgbuilt, "dsEp_st");
  QPushButton *ppbTest = (QPushButton *)PwRcFindQt(rgbuilt, "dbEp_ct");
  QPushButton *ppbOK = (QPushButton *)PwRcFindQt(rgbuilt, "IDOK");
  QPushButton *ppbCancel = (QPushButton *)PwRcFindQt(rgbuilt, "IDCANCEL");
  QPushButton *ppbDebug = NULL;
#ifdef PROMETHEIA
  // Debug, on the Prometheia page only: a button of this build's, not the
  // resource's -- the Win32 oracle has no Prometheia -- placed beside
  // Test and sized like it.
  if (ppbTest != NULL) {
    ppbDebug = new QPushButton("&Debug...", &dlg);
    ppbDebug->setObjectName("dbEp_dbg");
    ppbDebug->setGeometry(ppbTest->x() + ppbTest->width() +
      ppbTest->height() / 3, ppbTest->y(), ppbTest->width(),
      ppbTest->height());
    ppbDebug->setVisible(fFalse);
    QObject::connect(ppbDebug, &QPushButton::clicked, &dlg, [&dlg]() {
      ShowPromDebugQt(&dlg);
    });
  }
#endif
  for (i = 0; i < cEphParamRowQt; i++) {
    rgplRow[i] = (QLabel *)PwRcFindIdxQt(rgbuilt, "dsEp_p", i+1);
    rgpeRow[i] = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deEp_p", i+1);
    rgppbRow[i] = (QPushButton *)PwRcFindIdxQt(rgbuilt, "dbEp_b", i+1);
  }
  // The description and the result are sentences, and a Test result runs
  // to several lines; an empty label in the resource is never wrapped by
  // the builder, which only wraps text it can measure.
  if (plDesc != NULL) {
    plDesc->setWordWrap(fTrue);
    plDesc->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  }
  if (plStatus != NULL) {
    plStatus->setWordWrap(fTrue);
    plStatus->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    plStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
  }

  for (i = 0; i < cEphParam; i++)
    rgstrVal[i] = QString::fromLocal8Bit(SzSet(us.rgszEphParam[i]));
  rgstrVal[iepRowPath] = QString::fromLocal8Bit(SzSet(us.rgszPath[1]));

  // The line under the rows: the picked source's live state, refreshed on
  // a timer and at once whenever the selection or a field changes, until a
  // Test result takes it -- which then stays only while it is about what
  // is on screen. A result left up after another source was picked read
  // as that source's verdict (found 2026-10-24, from a screenshot).
  // Whether the rows hold anything other than the settings in force: the
  // in-use source's state describes those, not what is typed here.
  auto FTyped = [&]() -> flag {
    for (int iep = 0; iep < cEphParam; iep++)
      if (rgstrVal[iep] != QString::fromLocal8Bit(SzSet(us.rgszEphParam[iep])))
        return fTrue;
    return rgstrVal[iepRowPath] !=
      QString::fromLocal8Bit(SzSet(us.rgszPath[1]));
  };
  auto RefreshStatus = [&]() {
    char szT[cchSzMax];
    QByteArray baKey = strKey.toUtf8();

    if (fHold || plStatus == NULL)
      return;
    SzEphDialogStatus(baKey.constData(), FTyped(), nTick, S(szT));
    if (plStatus->text() != QString::fromUtf8(szT))
      plStatus->setText(QString::fromUtf8(szT));
  };

  // Show the picked source: its description, its rows filled from what
  // was typed with what an empty one means shown greyed in it, the rows it
  // does not use hidden -- a row the selection cannot use is a control
  // that does nothing.
  auto ShowSource = [&]() {
    QByteArray baKey = strKey.toUtf8();
    EPHSRCDEF *pephsrc = PephsrcGet(IEphSrcFromKey(baKey.constData()));
    char szEmpty[cchSzMax];
    int iR;
    // A source this build has not got shows no rows -- nothing typed into
    // them could make it work -- and cannot be OKed, or every chart would
    // be cast through it and fail. The list keeps it, with its reason. One
    // whose own setting is wrong, a server's address, is not that: its
    // rows are where to put it right.
    flag fAvail = pephsrc != NULL && FEphSourceBuilt(baKey.constData());

    cRow = !fAvail ? 0 :
      CEphDialogRowsOf(baKey.constData(), rgiepRow, cEphParamRowQt);
    if (plDesc != NULL)
      plDesc->setText(pephsrc == NULL ? QString("Pick an ephemeris.") :
        QString::fromUtf8(pephsrc->szDesc) +
        (fAvail && cRow == 0 ? " Nothing to set up." : ""));
    if (ppbOK != NULL)
      ppbOK->setEnabled(pephsrc == NULL || fAvail);
    if (ppbDebug != NULL)
      ppbDebug->setVisible(strKey == "prometheia");
    for (iR = 0; iR < cEphParamRowQt; iR++) {
      flag fLive = iR < cRow;
      int iep = fLive ? rgiepRow[iR] : -1;
      int nKind = iep == iepRowPath ? epkPath :
        (fLive ? rgephparam[iep].ep.nKind : epkText);

      if (rgplRow[iR] != NULL) {
        rgplRow[iR]->setVisible(fLive);
        if (fLive)
          rgplRow[iR]->setText(iep == iepRowPath ?
            QString("Ephemeris Folder:") :
            QString::fromUtf8(rgephparam[iep].ep.szLabel) + ":");
      }
      if (rgpeRow[iR] != NULL) {
        rgpeRow[iR]->setVisible(fLive);
        if (fLive) {
          QSignalBlocker blk(rgpeRow[iR]);
          rgpeRow[iR]->setText(rgstrVal[iep]);
          rgpeRow[iR]->setCursorPosition(0);
          SzEphRowEmpty(iep, fFalse, S(szEmpty));
          rgpeRow[iR]->setPlaceholderText(QString::fromUtf8(szEmpty));
          SzEphRowEmpty(iep, fTrue, S(szEmpty));
          rgpeRow[iR]->setToolTip(QString::fromUtf8(szEmpty));
          rgpeRow[iR]->setEchoMode(nKind == epkToken ?
            QLineEdit::PasswordEchoOnEdit : QLineEdit::Normal);
        }
      }
      if (rgppbRow[iR] != NULL)
        rgppbRow[iR]->setVisible(fLive &&
          (nKind == epkPath || nKind == epkFile));
    }
    fHold = fFalse;
    RefreshStatus();
  };

  if (plist != NULL) {
    EPHSRCDEF *pephsrc;

    for (i = 0; i < CEphSrc(); i++) {
      pephsrc = PephsrcGet(i);
      if (pephsrc->FAvailable(S(szWhy)))
        sprintf2(S(sz), "%s", pephsrc->szName);
      else
        sprintf2(S(sz), "%s - %s", pephsrc->szName, szWhy);
      QListWidgetItem *pitem = new QListWidgetItem(QString::fromUtf8(sz),
        plist);
      pitem->setData(Qt::UserRole, i);
    }
    // The setting's first source is the one selected. A key this build
    // has no row for -- a newer build's settings file -- selects nothing,
    // and OK then leaves the setting alone.
    SzEphChainHead(us.szEphemSource, S(szHead));
    i = IEphSrcFromKey(szHead);
    if (i >= 0) {
      strKey = QString::fromUtf8(szHead);
      for (int j = 0; j < plist->count(); j++)
        if (plist->item(j)->data(Qt::UserRole).toInt() == i) {
          QSignalBlocker blk(plist);
          plist->setCurrentRow(j);
          break;
        }
    }
    // On the SELECTION, not the current row: a pick, not the row a Tab
    // into the list made current without selecting it (NListSelRowQt()).
    // This listened to currentRowChanged and asked whether that row was
    // selected -- which a mouse press makes current BEFORE it selects it,
    // so a click on a source changed nothing and OK applied the old one.
    // Only the keyboard and a test's setCurrentRow() select first.
    QObject::connect(plist, &QListWidget::itemSelectionChanged, &dlg,
      [&, plist]() {
      int iRow = NListSelRowQt(plist);
      if (iRow < 0)
        return;
      EPHSRCDEF *pephsrcT = PephsrcGet(
        plist->item(iRow)->data(Qt::UserRole).toInt());
      if (pephsrcT == NULL || strKey == QString::fromUtf8(pephsrcT->szKey))
        return;
      strKey = QString::fromUtf8(pephsrcT->szKey);
      ShowSource();
    });
    // Double-click is pick and OK, as in every list a dialog is built
    // around. The click before it has already picked the row -- and made
    // OK unavailable, when this build cannot use it.
    QObject::connect(plist, &QListWidget::itemDoubleClicked, &dlg,
      [&dlg, ppbOK](QListWidgetItem *) {
      if (ppbOK == NULL || ppbOK->isEnabled())
        dlg.accept();
    });
  }

  for (i = 0; i < cEphParamRowQt; i++) {
    int iRow = i;
    if (rgpeRow[i] != NULL)
      QObject::connect(rgpeRow[i], &QLineEdit::textChanged, &dlg,
        [&, iRow](CONST QString &str) {
        if (iRow < cRow)
          rgstrVal[rgiepRow[iRow]] = str.trimmed();
        // A Test result is about what WAS typed: take it down now.
        fHold = fFalse;
        RefreshStatus();
      });
    // Browse: a folder for the search path, a file for a file parameter,
    // starting where the field points when it points somewhere. A folder
    // opens on its PARENT with itself selected, as Windows' folder picker
    // shows it in the tree: opened inside, the picker reads every entry of
    // the folder first, and the Swiss folder of a full install holds
    // 887,000 files -- Browse sat for minutes (found 2026-10-24, by the
    // suite under nrvate.as).
    if (rgppbRow[i] != NULL && rgpeRow[i] != NULL)
      QObject::connect(rgppbRow[i], &QPushButton::clicked, &dlg,
        [&, iRow]() {
        flag fDir = iRow < cRow && rgiepRow[iRow] == iepRowPath;
        QLineEdit *pe = rgpeRow[iRow];
        char szAbs[cchSzMax];
        QByteArray baT = pe->text().toLocal8Bit();
        QString strStart, strSel;
        if (!baT.isEmpty()) {
          SzPathDirAbs(baT.constData(), S(szAbs));
          QFileInfo fi(QString::fromLocal8Bit(szAbs));
          strStart = fi.absolutePath();
          if (fDir && fi.isDir())
            strSel = fi.fileName();
        } else
          strStart = StrLastDirQt("Browse");
        // Only what this row can read.
        int iepB = iRow < cRow ? rgiepRow[iRow] : -1;
        QFileDialog dlgF(&dlg, fDir ? "Ephemeris Folder" : "Browse", strStart,
          fDir ? QString() : QString(
          iepB == epPrometheiaCatalog ? "Asteroid Catalogs (*.epm)" :
          iepB == epPrometheiaPerturbers ? "SPICE Kernels (*.bsp)" :
          iepB == epJplFile ? "JPL Ephemeris Files (*.eph *.4[0-9][0-9])" :
          "JPL Ephemeris Files (*.bsp *.eph *.4[0-9][0-9])") +
          ";;All Files (*)");
        dlgF.setFileMode(fDir ? QFileDialog::Directory :
          QFileDialog::ExistingFile);
        if (fDir)
          dlgF.setOption(QFileDialog::ShowDirsOnly, fTrue);
        if (!strSel.isEmpty())
          dlgF.selectFile(strSel);
        SizeFileDlgQt(&dlgF);
        if (dlgF.exec() == QDialog::Accepted &&
          !dlgF.selectedFiles().isEmpty()) {
          // Shown from its start, as Windows' SetDlgItemText() shows it:
          // setText() leaves the cursor at the end, and a long path read
          // "nraid/shares/..." cut mid-word.
          pe->setText(dlgF.selectedFiles()[0]);
          pe->setCursorPosition(0);
          NoteLastDirQt("Browse", dlgF.selectedFiles()[0]);
        }
      });
  }
  ShowSource();

  QTimer timStatus(&dlg);
  QObject::connect(&timStatus, &QTimer::timeout, &dlg, [&]() {
    nTick++;
    RefreshStatus();
  });
  timStatus.start(250);

  // Test: put what is on screen into force, ask the picked source ALONE
  // for three bodies at the chart's moment (FEphTestSource), and put the
  // saved settings back. The server is dropped on both sides of it, so the
  // test connects to the address typed and the next cast reconnects to the
  // address in force. The dialog is held still while it runs -- a server
  // or a web fetch can take seconds, and a click that landed meanwhile
  // would act on settings that are not the user's.
  if (ppbTest != NULL && plStatus != NULL)
    QObject::connect(ppbTest, &QPushButton::clicked, &dlg, [&]() {
      char szOut[cchSzMax*4];
      QByteArray baKey = strKey.toUtf8(), baChainSav, baPathSav;
      QByteArray rgbaSav[cEphParam];
      flag fOk;
      int iep;

      if (strKey.isEmpty()) {
        plStatus->setText("Pick an ephemeris to test.");
        fHold = fTrue;
        return;
      }
      baChainSav = QByteArray(SzSet(us.szEphemSource));
      baPathSav = QByteArray(SzSet(us.rgszPath[1]));
      for (iep = 0; iep < cEphParam; iep++) {
        rgbaSav[iep] = QByteArray(SzSet(us.rgszEphParam[iep]));
        QByteArray baT = rgstrVal[iep].toLocal8Bit();
        FEphParamSet(iep, baT.constData());
      }
      {
        QByteArray baT = rgstrVal[iepRowPath].toLocal8Bit();
        FCloneSz(baT.isEmpty() ? NULL : baT.constData(), &us.rgszPath[1]);
      }
      EphSourceSet(baKey.constData());
      is.fSwissPathSet = fFalse;
      EphSrvFinalizeQt();
      timStatus.stop();
      fHold = fTrue;
      plStatus->setText("Testing...");
      dlg.setEnabled(fFalse);
      plStatus->repaint();
      QApplication::setOverrideCursor(Qt::WaitCursor);
      fOk = FEphTestSource(baKey.constData(), S(szOut));
      QApplication::restoreOverrideCursor();
      dlg.setEnabled(fTrue);

      for (iep = 0; iep < cEphParam; iep++)
        FEphParamSet(iep, rgbaSav[iep].constData());
      FCloneSz(baPathSav.isEmpty() ? NULL : baPathSav.constData(),
        &us.rgszPath[1]);
      EphSourceSet(baChainSav.constData());
      is.fSwissPathSet = fFalse;
      EphSrvFinalizeQt();
#ifdef PROMETHEIA
      // And the engine, which is on the files just tested, or closed by
      // their failure: the line under the rows reports its state as the
      // settings in use's own, and named a file that was only tried out.
      // Start reopens only if the files differ.
      if (baKey == "prometheia")
        ephsrcPrometheia.Start();
#endif
      fTested = fTrue;
      plStatus->setText(QString::fromUtf8(szOut));
      (void)fOk;
      timStatus.start(250);
      ppbTest->setFocus();
    });

  if (ppbOK != NULL) {
    ppbOK->setDefault(fTrue);
    QObject::connect(ppbOK, &QPushButton::clicked, &dlg, &QDialog::accept);
  }
  if (ppbCancel != NULL)
    QObject::connect(ppbCancel, &QPushButton::clicked, &dlg,
      &QDialog::reject);

  PrepareDialogQt(&dlg);
  FocusDialogQt(plist);
  flag fAccepted;
  for (;;) {
    QString strErr;
    fAccepted = dlg.exec() == QDialog::Accepted;
    // An address that is not one is not saved: every chart would fail on it.
    if (!fAccepted || strKey != "server" ||
      FEphSrvUrlQt(rgstrVal[epServerUrl], &strErr))
      break;
    QMessageBox::warning(gi.qwind, szAppName, strErr + ". Enter a host name, "
      "with a port if it needs one, such as \"localhost:47190\", or a "
      "\"ws://\" or \"wss://\" address.");
  }
#ifdef PROMETHEIA
  // A Debug window opened from here outlives the dialog: it moves to the
  // main window, where it is no longer blocked and keeps refreshing.
  if (!pdlgPromDebugQt.isNull() && pdlgPromDebugQt->parent() == &dlg) {
    QRect rc = pdlgPromDebugQt->geometry();
    pdlgPromDebugQt->setParent(gi.qwind, Qt::Window);
    pdlgPromDebugQt->setGeometry(rc);
    pdlgPromDebugQt->show();
  }
#endif
  if (!fAccepted) {
    // A Test let the main window's own redraws, if any came while it
    // waited on a server, run under the settings being tested.
    if (fTested)
      RecastAndRedrawQt();
    return;
  }

  // Every setting as typed, stored WHOLE rather than through a cchSzMax
  // buffer: both stores clone, and a 255-byte copy silently shortened a
  // long path merely because the dialog had been opened and OK pressed
  // (phase 8 review, E4).
  for (i = 0; i < cEphParam; i++) {
    QByteArray baVal = rgstrVal[i].toLocal8Bit();
    if (!FEqSz(SzSet(us.rgszEphParam[i]), baVal.constData()))
      FEphParamSet(i, baVal.constData());
  }
  {
    QByteArray baPath = rgstrVal[iepRowPath].toLocal8Bit();
    if (!FEqSz(SzSet(us.rgszPath[1]), baPath.constData())) {
      FCloneSz(baPath.isEmpty() ? NULL : baPath.constData(), &us.rgszPath[1]);
      is.fSwissPathSet = fFalse;
    }
  }
  if (!strKey.isEmpty()) {
    QByteArray baKey = strKey.toUtf8();
    EphSourceSet(SzEphSourceForKey(baKey.constData()));
  }
  // New settings: a failure said under the old ones is said again.
  is.fNoEphFile = fFalse;
  RecastAndRedrawQt();
}


// The font preferences live in qtdriver.cpp, beside the theme one, and
// are declared here the way that file's own helpers are. Two sets of the
// same three settings: the console font is the one text charts are drawn
// in, the menu font is the one everything else is.
extern QString StrConsoleFontQt(void);
extern int NConsoleFontSizeQt(void);
extern void SetConsoleFontQt(CONST char *szFamily, int nSize);
extern flag FConsoleAntialiasQt(void);
extern void SetConsoleAntialiasQt(flag f);
extern QStringList RgstrConsoleFontQt(void);
extern QString StrMenuFontQt(void);
extern int NMenuFontSizeQt(void);
extern void SetMenuFontQt(CONST char *szFamily, int nSize);
extern flag FMenuAntialiasQt(void);
extern void SetMenuAntialiasQt(flag f);
extern QStringList RgstrMenuFontQt(void);
extern void ApplyUiFontQt(void);


// One row of the font picker: a label, the family, "Size:", the size, and
// the antialias checkbox, laid out left to right at the widths they
// actually measure. Fixed boxes in the resource's units were what clipped
// "Console Font:" behind the combo beside it and left the size combo
// showing "Charac" for "Character Scale". The two combo widths are passed
// in rather than measured here so both rows line up. Returns the x the
// row needs, so the dialog can be widened to the wider of them.

static int XLayoutFontRowQt(QWidget **rgpw, int xLeft, int yRow,
  int dxLab, int dxFace, int dxSize, int dxPad, int dyCtl)
{
  int rgdx[5], x = xLeft, i, dy;

  rgdx[0] = dxLab;
  rgdx[1] = dxFace;
  rgdx[2] = rgpw[2]->sizeHint().width();
  rgdx[3] = dxSize;
  rgdx[4] = rgpw[4]->sizeHint().width();
  for (i = 0; i < 5; i++) {
    // The combos get the row's full height; a label or checkbox is
    // centred on it at the height it asks for.
    dy = (i == 1 || i == 3) ? dyCtl : rgpw[i]->sizeHint().height();
    rgpw[i]->setGeometry(x, yRow + (dyCtl - dy)/2, rgdx[i], dy);
    x += rgdx[i] + ((i == 0 || i == 2) ? dxPad/2 : dxPad);
  }
  return x - dxPad + xLeft;
}

// Display settings, equivalent to Windows' DlgDisplay: date/time/number
// formatting, aspect count and requirements, eclipse display, and the
// angle/rulership restriction checkbox grids.

// Display Settings, transcribed from dlgDisplay. The checkbox to flag
// mapping is taken from Windows' own DlgDisplay handler.

// The "no preference" entry in each of the two font size combos: 0 in
// astrolog.as, and a word rather than a number on screen because that is
// what it means. Named here so the load side and the read-back agree.
static CONST char *szFontSizeAutoQt = "Character Scale";
static CONST char *szMenuSizeAutoQt = "Desktop Size";

// One of those two words, or a number. Returns -1 for anything else, which
// FValidFontSizeQt() rejects and the caller reports.
static int NFontSizeFieldQt(CONST QString &str, CONST char *szAuto)
{
  QString strT = str.trimmed();

  if (strT.isEmpty() || strT == QString(szAuto))
    return 0;
  for (int i = 0; i < strT.size(); i++)
    if (!strT[i].isDigit())
      return -1;
  return NFieldQt(strT);
}

void ShowDisplayDialogQt()
{
  CONST RCFLAG rgflag[] = {
    {"dxDi_Yd", -1, &us.fEuroDate,   fFalse},
    {"dxDi_Yt", -1, &us.fEuroTime,   fFalse},
    {"dxDi_Yz",  1, &us.fOffsetOnly, fFalse},
    {"dxDi_Yv", -1, &us.fEuroDist,   fFalse},
    {"dxDi_Yr", -1, &us.fRound,      fFalse},
    {"dxDi_b",   0, &us.fSeconds,    fFalse},
    {"dxDi_b",   1, &us.fSecond1K,   fFalse},
    {"dxDi_b",   2, &us.fSecondHide, fFalse},
    {"dxDi_YC", -1, &us.fSmartCusp,  fFalse},
    {"dxDi_AP", -1, &us.fParallel2,  fFalse},
    {"dxDi_gd", -1, &us.fDistance,   fFalse},
    {"dxDi_Y",   8, &us.fClip80,     fFalse},
    {"dxDi_I",   0, &us.fSabian,     fFalse},
    {"dxDi_Yu", -1, &us.fEclipse,    fFalse},
    // Windows' box reads "only at location", the flag "anywhere".
    {"dxDi_Yu",  0, &us.fEclipseAny, fTrue} };
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  char sz[cchSzMax];
  int na, nro, ni;
  real ryw;

  dlg.setWindowTitle(szTitleDisplay);
  RcBuildDialogQt(&dlg, rgctlDisplay, cctlDisplay, dxDisplay, dyDisplay,
    &rgbuilt);
  RcLoadFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));
  // The two arrays of restriction boxes, dxDi_z0.. and dxDi_r0..
  for (int i = 0; i < 6; i++) {
    QCheckBox *pcb = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxDi_z", i);
    if (pcb != NULL)
      pcb->setChecked(ignorez[i] != 0);
  }
  for (int i = 0; i < 5; i++) {
    QCheckBox *pcb = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxDi_r", i);
    if (pcb != NULL)
      pcb->setChecked(ignore7[i] != 0);
  }
  RcLoadRadioQt(rgbuilt, 4, 4, us.nDegForm);
  RcLoadRadioQt(rgbuilt, 8, 4, us.nCharset);
  RcLoadRadioQt(rgbuilt, 12, 3, us.nAppSep);

  QLineEdit *peAsp = (QLineEdit *)PwRcFindQt(rgbuilt, "deDi_A");
  QLineEdit *peReq = (QLineEdit *)PwRcFindQt(rgbuilt, "deDi_RO");
  QLineEdit *peWid = (QLineEdit *)PwRcFindQt(rgbuilt, "deDi_I");
  QLineEdit *peSta = (QLineEdit *)PwRcFindQt(rgbuilt, "deDi_Yw");
  if (peAsp != NULL)
    peAsp->setText(QString::number(us.nAsp));
  if (peReq != NULL)
    peReq->setText(StrSzQt(SzObjNameQt(us.objRequire)));
  if (peWid != NULL)
    peWid->setText(QString::number(us.nScreenWidth));
  if (peSta != NULL)
    peSta->setText(SzFormatRQt(us.rStation, -6));

  // The font pickers, which Windows' dlgDisplay has no counterpart for.
  // Added here rather than to astrolog.rc on purpose: the resource is the
  // Windows build's too, and a control there would be dead in it. So the
  // resource's own layout is left exactly as it is and these two rows are
  // added underneath, with the buttons moved down to make room -- the
  // same arrangement the Interface Theme menu items use, and stored in
  // the same place: astrolog.as, as "-WF"/"=WFa" and "-WG"/"=WGa". They
  // spent two days in a QSettings file of their own, on the reasoning
  // that window chrome is not an astrological setting; that bought
  // nothing and cost a second configuration file in a different place
  // per platform, so the maintainer had it merged back.
  QFontMetrics fmDlg(dlg.font());
  int dxBase = fmDlg.averageCharWidth(), dyBase = fmDlg.height();
  // In the resource's own units. Its content ends at y 250 (the Rising
  // and Setting group, 215 + 35), so the first row goes at 254, the next
  // two 20 below the one before, at the resource's own spacing for a row
  // of controls 14 tall. The buttons then move below all three -- below
  // everything rather than on top of the group box, which is what
  // putting them at the old button line did. How far they move is
  // measured from where they actually are rather than assumed, and the
  // dialog grows by the same.
  int yRow = 254, dyRow = 20, dyCtl = 14 * dyBase / 8;
  int yBtn = (yRow + 2*dyRow) * dyBase / 8 + dyCtl + dyBase;
  QWidget *pwOk = PwRcFindQt(rgbuilt, "IDOK");
  QWidget *pwCancel = PwRcFindQt(rgbuilt, "IDCANCEL");
  int dyGrow = pwOk != NULL ? Max(yBtn - pwOk->y(), 0) :
    (dyRow + 20) * dyBase / 8;
  if (pwOk != NULL)
    pwOk->move(pwOk->x(), pwOk->y() + dyGrow);
  if (pwCancel != NULL)
    pwCancel->move(pwCancel->x(), pwCancel->y() + dyGrow);

  QLabel *plFont = new QLabel("Console &Font:", &dlg);
  QComboBox *pcbFont = new QComboBox(&dlg);
  QLabel *plSize = new QLabel("Size:", &dlg);
  QComboBox *pcbSize = new QComboBox(&dlg);
  QCheckBox *pchAa = new QCheckBox("&Smooth", &dlg);
  QLabel *plMenu = new QLabel("M&enu Font:", &dlg);
  QComboBox *pcbMenu = new QComboBox(&dlg);
  QLabel *plMenuSize = new QLabel("Size:", &dlg);
  QComboBox *pcbMenuSize = new QComboBox(&dlg);
  QCheckBox *pchMenuAa = new QCheckBox("Sm&ooth", &dlg);
  // The aspect list's sort order, "-WA" in astrolog.as: object number
  // (the ephemeris's own order, the default) or the names alphabetically.
  // The two radios share the dialog as their parent, which makes them
  // exclusive without a button group.
  QLabel *plSort = new QLabel("Aspect List Sort:", &dlg);
  QRadioButton *prbObj = new QRadioButton("Object o&rder", &dlg);
  QRadioButton *prbAlpha = new QRadioButton("&Alphabetical", &dlg);
  pchAa->setToolTip("Antialias the text charts");
  pchMenuAa->setToolTip("Antialias the menus and dialogs");
  pchAa->setChecked(FConsoleAntialiasQt());
  pchMenuAa->setChecked(FMenuAntialiasQt());
  plFont->setBuddy(pcbFont);
  plSize->setBuddy(pcbSize);
  plMenu->setBuddy(pcbMenu);
  plMenuSize->setBuddy(pcbMenuSize);
  // Editable, like every combo box in astrolog.rc (all 202 of them are
  // CBS_DROPDOWN), and for the same reason: these four are the only
  // controls for settings the switches accept a wider range for than any
  // list can hold. "-WF" takes any family name and any size from 6 to 48;
  // the family list here is the FIXED PITCH faces this machine has and
  // the size list about twenty round numbers. Anything outside either had
  // no way of being shown, so the combo fell back on its first entry and
  // OK wrote that -- measured: console size 21 and menu size 15 came back
  // as 0 from one open-and-OK, and a proportional console face came back
  // as whatever fixed-pitch family sorted first.
  pcbFont->setEditable(fTrue);
  pcbMenu->setEditable(fTrue);
  pcbSize->setEditable(fTrue);
  pcbMenuSize->setEditable(fTrue);
  pcbFont->addItems(RgstrConsoleFontQt());
  pcbMenu->addItems(RgstrMenuFontQt());
  QString strFont = StrConsoleFontQt();
  if (strFont.isEmpty())
    strFont = "Liberation Mono";
  pcbFont->setEditText(strFont);
  QString strMenu = StrMenuFontQt();
  if (strMenu.isEmpty())
    strMenu = "Liberation Sans";
  pcbMenu->setEditText(strMenu);
  // "Character Scale" is the -Xs behaviour the console had before there
  // was a choice, and "Desktop Size" is what the interface followed, so
  // each stays the default and nothing moves for anyone who does not open
  // this.
  pcbSize->addItem(szFontSizeAutoQt, 0);
  for (int nSize = 8; nSize <= 32; nSize += (nSize < 20 ? 1 : 2))
    pcbSize->addItem(QString::number(nSize), nSize);
  pcbSize->setEditText(NConsoleFontSizeQt() > 0 ?
    QString::number(NConsoleFontSizeQt()) : QString(szFontSizeAutoQt));
  pcbMenuSize->addItem(szMenuSizeAutoQt, 0);
  for (int nSize = 7; nSize <= 20; nSize += (nSize < 14 ? 1 : 2))
    pcbMenuSize->addItem(QString::number(nSize), nSize);
  pcbMenuSize->setEditText(NMenuFontSizeQt() > 0 ?
    QString::number(NMenuFontSizeQt()) : QString(szMenuSizeAutoQt));

  // Now that both know what they hold, measure. The family combos are
  // capped: a system with a few hundred families has one with a very long
  // name in it, and sizeHint() would make the dialog as wide as that.
  QWidget *rgpwCon[5] = {plFont, pcbFont, plSize, pcbSize, pchAa};
  QWidget *rgpwMen[5] = {plMenu, pcbMenu, plMenuSize, pcbMenuSize,
    pchMenuAa};
  int xLeft = 5 * dxBase / 4, dxPad = dxBase * 2;
  int dxLab = Max(plFont->sizeHint().width(), plMenu->sizeHint().width());
  int dxFace = Min(Max(pcbFont->sizeHint().width(),
    pcbMenu->sizeHint().width()), 28 * dxBase);
  int dxSize = Max(pcbSize->sizeHint().width(),
    pcbMenuSize->sizeHint().width());
  int xEnd = XLayoutFontRowQt(rgpwCon, xLeft, yRow * dyBase / 8,
    dxLab, dxFace, dxSize, dxPad, dyCtl);
  xEnd = Max(xEnd, XLayoutFontRowQt(rgpwMen, xLeft,
    (yRow + dyRow) * dyBase / 8, dxLab, dxFace, dxSize, dxPad, dyCtl));

  // The sort row, laid out like the two above it: the label in their
  // label column, the radios side by side where the combos sit, each
  // centred on the row's height.
  prbObj->setChecked(!FSortObjAlphaQt());
  prbAlpha->setChecked(FSortObjAlphaQt());
  {
    int ySort = (yRow + 2*dyRow) * dyBase / 8;
    int dyObj = prbObj->sizeHint().height(),
      dyAlpha = prbAlpha->sizeHint().height(),
      dyLab2 = plSort->sizeHint().height();
    int xSort = xLeft + dxLab + dxPad;

    plSort->setGeometry(xLeft, ySort + (dyCtl - dyLab2)/2, dxLab, dyLab2);
    prbObj->setGeometry(xSort, ySort + (dyCtl - dyObj)/2,
      prbObj->sizeHint().width(), dyObj);
    xSort += prbObj->sizeHint().width() + dxPad;
    prbAlpha->setGeometry(xSort, ySort + (dyCtl - dyAlpha)/2,
      prbAlpha->sizeHint().width(), dyAlpha);
    xEnd = Max(xEnd, xSort + prbAlpha->sizeHint().width());
  }

  // Widen only if the rows need it, and take the buttons along so they
  // stay on the right edge they were laid out against.
  int dxGrow = Max(xEnd - dlg.width(), 0);
  if (dxGrow > 0) {
    if (pwOk != NULL)
      pwOk->move(pwOk->x() + dxGrow, pwOk->y());
    if (pwCancel != NULL)
      pwCancel->move(pwCancel->x() + dxGrow, pwCancel->y());
  }
  dlg.setFixedSize(dlg.width() + dxGrow, dlg.height() + dyGrow);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  // The size comes from the TEXT, not from currentData(): an editable
  // combo whose text was typed rather than picked has no current index,
  // so its data is empty and toInt() would read 0.
  int nSizeCon = NFontSizeFieldQt(pcbSize->currentText(), szFontSizeAutoQt);
  int nSizeMen = NFontSizeFieldQt(pcbMenuSize->currentText(),
    szMenuSizeAutoQt);
  if (!FValidFontSizeQt(nSizeCon))
    { ErrorEnsureQt(&dlg, nSizeCon, "console font size"); goto LAgain; }
  if (!FValidFontSizeQt(nSizeMen))
    { ErrorEnsureQt(&dlg, nSizeMen, "menu font size"); goto LAgain; }
  // Validate before writing anything, as Windows does, so one bad field
  // can't leave the settings half applied.
  na = us.nAsp; nro = us.objRequire;
  ni = us.nScreenWidth; ryw = us.rStation;
  if (peAsp != NULL) {
    SzFieldQt(sz, peAsp->text());
    na = NParseSz(sz, pmAspect);
  }
  if (peReq != NULL) {
    SzFieldQt(sz, peReq->text());
    nro = NParseSz(sz, pmObject);
  }
  if (peWid != NULL)
    ni = NFieldQt(peWid->text());
  if (peSta != NULL)
    ryw = RFieldQt(peSta->text());
  if (!FValidAspect(na)) {
    ErrorEnsureQt(&dlg, na, "aspect count");
    goto LAgain;
  }
  if (!(FItem(nro) || nro == -1)) {
    ErrorEnsureQt(&dlg, nro, "required object");
    goto LAgain;
  }
  if (!FValidScreen(ni)) {
    ErrorEnsureQt(&dlg, ni, "text columns");
    goto LAgain;
  }
  if (ryw < 0.0) {
    ErrorEnsureRQt(&dlg, ryw, "stationary velocity");
    goto LAgain;
  }

  SetConsoleFontQt(pcbFont->currentText().toUtf8().constData(),
    nSizeCon);
  SetConsoleAntialiasQt(pchAa->isChecked());
  SetMenuFontQt(pcbMenu->currentText().toUtf8().constData(), nSizeMen);
  SetMenuAntialiasQt(pchMenuAa->isChecked());
  SetSortObjAlphaQt(prbAlpha->isChecked());
  // The interface font is applied here rather than at the next start:
  // QApplication::setFont() reaches every widget that hasn't been given
  // one of its own, which is the menus and this dialog's own children.
  ApplyUiFontQt();

  RcStoreFlagsQt(rgbuilt, rgflag, CRcFlag(rgflag));
  for (int i = 0; i < 6; i++) {
    QCheckBox *pcb = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxDi_z", i);
    if (pcb != NULL)
      ignorez[i] = pcb->isChecked();
  }
  for (int i = 0; i < 5; i++) {
    QCheckBox *pcb = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxDi_r", i);
    if (pcb != NULL)
      ignore7[i] = pcb->isChecked();
  }
  // The ray rulership table is built on demand; Windows builds it here
  // when the box is cleared, and without it the ray dignities stay blank
  // until something else happens to ask for the table.
  if (!ignore7[rrRay])
    EnsureRay();
  us.nDegForm = NRcStoreRadioQt(rgbuilt, 4, 4, us.nDegForm);
  us.nCharset = NRcStoreRadioQt(rgbuilt, 8, 4, us.nCharset);
  us.nAppSep = NRcStoreRadioQt(rgbuilt, 12, 3, us.nAppSep);
  // Raising the count has to un-restrict what it now includes, and that
  // loop must read the OLD us.nAsp -- so both loops run before the
  // assignment below. Windows assigns us.nAsp first, so its copy iterates
  // zero times and its count can only ever be lowered; diverging from
  // that is deliberate (QT_GUI_PLAN.md 8.12) and TestAspectCountQt()
  // drives both directions.
  for (int i = us.nAsp + 1; i <= na; i++)
    ignorea[ASPT(i)] = fFalse;
  for (int i = na + 1; i <= cAspect; i++)
    ignorea[ASPT(i)] = fTrue;
  us.nAsp = na;
  us.objRequire = nro;
  us.nScreenWidth = ni;
  us.rStation = ryw;
  AdjustAspectCount();
  SyncDisplayMenuQt();
  RecastAndRedrawQt();
}


// Moon restrictions, equivalent to Windows' DlgMoons: which individual
// moons and center-of-body points are shown, using the same shared
// checkbox-list dialog the main Restrictions menu items use, with
// Windows' per-planet "toggle this group of moons" buttons.

void ShowMoonRestrictDialogQt()
{
  // The per planet toggles cover the moon ranges dlgMoons groups them by.
  CONST RCRESBUT rgbut[] = {
    {"dbMo_Rm",  0, resSet,    moonsLo,    cobHi,      NULL},
    {"dbMo_Rm",  1, resClear,  moonsLo,    cobHi,      NULL},
    {"dbMo_Mar",-1, resToggle, moonsLo+0,  moonsLo+1,  NULL},
    {"dbMo_Jup",-1, resToggle, moonsLo+2,  moonsLo+5,  NULL},
    {"dbMo_Sat",-1, resToggle, moonsLo+6,  moonsLo+13, NULL},
    {"dbMo_Ura",-1, resToggle, moonsLo+14, moonsLo+18, NULL},
    {"dbMo_Nep",-1, resToggle, moonsLo+19, moonsLo+21, NULL},
    {"dbMo_Plu",-1, resToggle, moonsLo+22, moonsLo+26, NULL},
    {"dbMo_COB",-1, resToggle, cobLo,      cobHi,      NULL} };

  ShowRcRestrictQt(szTitleMoons, rgctlMoons, cctlMoons,
    dxMoons, dyMoons, moonsLo, cobHi, ignore.rgn,
    rgbut, (int)(sizeof(rgbut)/sizeof(RCRESBUT)));
}


// Moon object settings, equivalent to Windows' DlgObjectM: per moon/COB
// object orb/color settings (the same grid shape as
// ShowObject2DialogQt()), plus 3 moon chart display toggles.

void ShowMoonObjectDialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QVector<QLineEdit *> rgpeOrb, rgpeAdd, rgpeInf;
  QVector<QComboBox *> rgpcbColor;
  int i, j;

  dlg.setWindowTitle(szTitleObjectM);
  RcBuildDialogQt(&dlg, rgctlObjectM, cctlObjectM, dxObjectM, dyObjectM,
    &rgbuilt);
  for (i = moonsLo; i <= cobHi; i++) {
    j = i - moonsLo;
    QLineEdit *peOrb = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deo", j+1);
    QLineEdit *peAdd = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dea", j+1);
    QLineEdit *peInf = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "dei", j+1);
    QComboBox *pcbColor = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dck", j);
    if (peOrb != NULL)
      peOrb->setText(SzFormatRQt(rgobjset[i].orb, -2));
    if (peAdd != NULL)
      peAdd->setText(SzFormatRQt(rgobjset[i].add, -1));
    if (peInf != NULL)
      peInf->setText(SzFormatRQt(rgobjset[i].inf, -2));
    FillColorComboQt(pcbColor, rgobjset[i].kolor, 3);
    RcLabelObjRowQt(rgbuilt, j+1, i);
    rgpeOrb.append(peOrb); rgpeAdd.append(peAdd);
    rgpeInf.append(peInf); rgpcbColor.append(pcbColor);
  }
  // The three settings dlgObjectM carries below its grid.
  QCheckBox *pcbMove = (QCheckBox *)PwRcFindQt(rgbuilt, "dxMo_Ym");
  QCheckBox *pcbSep = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxMo_", 80);
  QCheckBox *pcbWheel = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxMo_X", 8);
  if (pcbMove != NULL)
    pcbMove->setChecked(us.fMoonMove != 0);
  if (pcbSep != NULL)
    pcbSep->setChecked(us.fMoonChartSep != 0);
  if (pcbWheel != NULL)
    pcbWheel->setChecked(gs.fMoonWheel != 0);

  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  // Windows validates every row BEFORE storing any of them -- its
  // "for (j = 0; j <= 1; j++)" two-pass loop (wdialog.cpp:1600) -- so one
  // bad value refuses the dialog instead of half-applying it. This stored
  // straight through.
  //
  // The colour is the one that matters beyond tidiness. KvFromKi() is
  // "ki >= 0 ? rgbbmp[ki] : -ki" and rgbbmp[] holds cColor2 entries, so a
  // number typed into a colour box is an unbounded index into it on every
  // redraw. Same shape as the telescope planet field, and Windows guards
  // it in all four of these dialogs with the validator each range wants.
  for (i = moonsLo; i <= cobHi; i++) {
    real rOrb, rAdd;
    int kT;

    j = i - moonsLo;
    if (rgpeOrb[j] == NULL)
      continue;
    rOrb = RFieldQt(rgpeOrb[j]->text());
    rAdd = RFieldQt(rgpeAdd[j]->text());
    kT = NColorFromComboQt(rgpcbColor[j]);
    if (!FBetween(rOrb, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rOrb, "max orb"); goto LAgain; }
    if (!FBetween(rAdd, -rDegMax, rDegMax))
      { ErrorEnsureRQt(&dlg, rAdd, "orb addition"); goto LAgain; }
    if (!FValidColorMA(kT))
      { ErrorEnsureQt(&dlg, kT, "color"); goto LAgain; }
  }
  if (pcbMove != NULL)
    us.fMoonMove = pcbMove->isChecked();
  if (pcbSep != NULL)
    us.fMoonChartSep = pcbSep->isChecked();
  if (pcbWheel != NULL)
    gs.fMoonWheel = pcbWheel->isChecked();
  for (i = moonsLo; i <= cobHi; i++) {
    j = i - moonsLo;
    if (rgpeOrb[j] == NULL)
      continue;
    rgobjset[i].orb = RFieldQt(rgpeOrb[j]->text());
    rgobjset[i].add = RFieldQt(rgpeAdd[j]->text());
    rgobjset[i].inf = RFieldQt(rgpeInf[j]->text());
    rgobjset[i].kolor = NColorFromComboQt(rgpcbColor[j]);
  }
  RecastAndRedrawQt();
}


// Split one Object Customization definition string ("h120", "Mar",
// "2 n", "j2 nHS") into the four values Astrolog keeps for it. Windows
// open-codes this parse twice inside DlgCustom; it is wanted in three
// places here -- validate, apply, and Lookup Names -- so it lives in one
// function rather than being copied a third and fourth time.

// Parse one Object Customization definition string into an OBJDEF. The
// parse itself is FObjDefParse() in calc.cpp, called rather than copied.
// An empty field comes back as an invalid object rather than parsing as
// object zero, so the dialog's own validation message fires.
static void ParseCustomDefQt(CONST QString &str, OBJDEF *pod)
{
  QByteArray ba = BaStrQt(str);

  if (!FObjDefParse(ba.constData(), pod)) {
    pod->nTyp = 2; pod->nObj = -1;
    pod->nPnt = pod->nFlg = 0;
  }
}


// What to say about a definition that is not a body, in either dialog that
// takes one. It names the text: the number it parsed to, -1, means nothing
// to whoever typed "2010 KZ93".

static QString StrBodyErrorQt(CONST QString &str)
{
  if (str.trimmed().isEmpty())
    return "An object definition is empty.";
  return QString("No body in the installed catalog is called \"%1\". Enter a name, a designation "
    "such as \"2010 KZ39\", or an asteroid's number.").arg(str.trimmed());
}


// "Lookup Names" (dbCu_l in Windows' DlgCustom): fill in every display
// name still left blank or "???" by resolving its definition string to
// the canonical name. Names already filled in are left alone.

static void LookupCustomNamesQt(QVector<QLineEdit *> &rgpeName,
  QVector<QLineEdit *> &rgpeDef)
{
  char sz[cchSzMax];
  OBJDEF od;
  int i;

  for (i = 0; i < rgpeName.size(); i++) {
    QString strName = rgpeName[i]->text();
    if (!strName.isEmpty() && strName != szObjUnknown)
      continue;
    ParseCustomDefQt(rgpeDef[i]->text(), &od);
    // A definition that does not parse names nothing: Windows skips the
    // row, and this wrote "???" beside it.
    if (od.nTyp == 2 && od.nObj == -1)
      continue;
    // SzObjSelName() covers every definition type now, the JPL Horizons
    // web query included, and remembers the name it answers -- so a name
    // this button shows is a name the program accepts back.
    SzObjSelName(S(sz), od.nTyp, od.nObj);
    rgpeName[i]->setText(StrSzQt(sz));
  }
}


// Object customization, equivalent to Windows' DlgCustom: redefine each of
// the "custom" (Uranian/dwarf) objects to instead track a hypothetical
// point, a JPL/JPL Horizons body, a moon, an existing object's midpoint, or
// an Arabic part, using the same compact definition-string syntax Windows
// uses (e.g. "h120" for hypothetical Vulcan, "2 n" for the Moon's north
// node point).

// Object Customization, transcribed from dlgCustom: denNN is the display
// name and dedNN the definition, both numbered from one over the range.

void ShowCustomDialogQt()
{
  AstroDialogQt dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QVector<QLineEdit *> rgpeName, rgpeDef;
  OBJDEF od;
  int i, j;
  char sz[cchSzMax];

  dlg.setWindowTitle(szTitleCustom);
  RcBuildDialogQt(&dlg, rgctlCustom, cctlCustom, dxCustom, dyCustom,
    &rgbuilt);
  for (i = custLo; i <= custHi; i++) {
    j = i - custLo;
    QLineEdit *peName = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "den", j+1);
    QLineEdit *peDef = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "ded", j+1);
    rgpeName.append(peName);
    rgpeDef.append(peDef);
    if (peName != NULL)
      peName->setText(StrSzQt(szObjDisp[i]));
    if (peDef == NULL)
      continue;

    // The definition formatter lives in SzObjDefFormat() now; this used
    // to be its second open-coded copy.
    ObjDefGet(custLo + j, &od);
    SzObjDefFormat(S(sz), &od);
    peDef->setText(StrSzQt(sz));
  }

  QPushButton *ppbLookup = (QPushButton *)PwRcFindQt(rgbuilt, "dbCu_l");
  if (ppbLookup != NULL)
    QObject::connect(ppbLookup, &QPushButton::clicked, &dlg,
      [&rgpeName, &rgpeDef]() { LookupCustomNamesQt(rgpeName, rgpeDef); });
  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
LAgain:
  if (dlg.exec() != QDialog::Accepted)
    return;

  for (i = custLo; i <= custHi; i++) {
    j = i - custLo;
    ParseCustomDefQt(rgpeDef[j]->text(), &od);
    // The dialog stays up with the bad row focused: there are some
    // fifty rows here, and closing over one of them lost all the rest.
    if (!FValidCustom(od.nObj, od.nTyp)) {
      rgpeDef[j]->setFocus();
      rgpeDef[j]->selectAll();
      QMessageBox::warning(&dlg, szAppName,
        StrBodyErrorQt(rgpeDef[j]->text()));
      goto LAgain;
    }
  }

  for (i = custLo; i <= custHi; i++) {
    j = i - custLo;
    ParseCustomDefQt(rgpeDef[j]->text(), &od);
    // The store and the glyph rule are ObjDefSet()'s.
    ObjDefSet(i, &od);

    QByteArray baName = BaStrQt(rgpeName[j]->text());
    SetObjDisp(i, baName.constData());
  }
  RecastAndRedrawQt();
}


// Object selections, this port's half of Windows' DlgObjectSel. Both are
// built from the same dlgObjectSel block in astrolog.rc, and both go
// through the shared SzObjSelDef()/SzObjSelName()/FObjSelParse() in
// calc.cpp, so the two builds cannot drift on what a field means.
//
// Every write below is bounded to uranLo..dwarfHi, and nothing is cleared
// wholesale. force[] and ignore[] are full range globals and this dialog
// shows a slice of them, so a forced midpoint on some object it does not
// display -- the Part of Fortune, say -- has to come through untouched.

// One column of a control grid, tabbed as a column: Tab to the row
// down, Shift+Tab to the row up, and past the bottom a handoff to
// pwAfter, the top of the next column. Installed per widget rather than
// setTabOrder() because the chain edit measurably does not hold here --
// an editable combo's focus lives in its line-edit proxy, and the key
// arrives at the combo only after the edit lets it propagate.
class TabColumnsQt : public QObject
{
public:
  TabColumnsQt(CONST QList<QWidget *> &rgpw, QWidget *pwAfter,
    QWidget *pwBefore, QObject *pparent,
    std::function<void (int)> fnLeft = nullptr) :
    QObject(pparent), rgpw(rgpw), pwAfter(pwAfter), pwBefore(pwBefore),
    fnLeft(fnLeft)
    { }
  bool eventFilter(QObject *pobj, QEvent *pev) override
  {
    if (pev->type() != QEvent::KeyPress)
      return QObject::eventFilter(pobj, pev);
    QKeyEvent *pe = static_cast<QKeyEvent *>(pev);
    if (pe->key() != Qt::Key_Tab && pe->key() != Qt::Key_Backtab)
      return QObject::eventFilter(pobj, pev);
    int i = rgpw.indexOf(qobject_cast<QWidget *>(pobj));
    if (i < 0)
      return QObject::eventFilter(pobj, pev);
    if (fnLeft)
      fnLeft(i);
    // A tab reason, not a programmatic one: an edit selects its text on
    // focus-in when the reason is a tab, which is the standard
    // select-on-tab so the next box's contents type over cleanly.
    if (pe->key() == Qt::Key_Tab) {
      if (i + 1 >= rgpw.size()) {
        if (pwAfter != NULL)
          pwAfter->setFocus(Qt::TabFocusReason);
        return true;
      }
      rgpw[i + 1]->setFocus(Qt::TabFocusReason);
      return true;
    }
    if (i > 0) {
      rgpw[i - 1]->setFocus(Qt::BacktabFocusReason);
      return true;
    }
    // Off the top hands back to the bottom of the previous column, the
    // same retracing the forward direction makes; only out of the first
    // column does it fall to the natural order, as it did coming in.
    if (pwBefore != NULL) {
      pwBefore->setFocus(Qt::BacktabFocusReason);
      return true;
    }
    return QObject::eventFilter(pobj, pev);
  }

private:
  QList<QWidget *> rgpw;
  QWidget *pwAfter;
  QWidget *pwBefore;
  std::function<void (int)> fnLeft;
};


void ShowObjectSelDialogQt()
{
  QDialog dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QVector<QCheckBox *> rgpcbShow;
  QVector<QComboBox *> rgpcbDef;
  QVector<QLineEdit *> rgpeName;
  QVector<QString> rgstrName0, rgstrDef0, rgstrDefLook;
  real rgforceSav[cObjSelRow];
  int rgTypSwissSav[cObjSelRow], rgObjSwissSav[cObjSelRow];
  // One OBJDEF a row rather than four arrays that have to stay aligned.
  OBJDEF rgod[cObjSelRow];
  real rgforce[cObjSelRow];
  char sz[cchSzMax];
  int i, j, iobj;

  dlg.setWindowTitle(szTitleObjectSel);
  RcBuildDialogQt(&dlg, rgctlObjectSel, cctlObjectSel, dxObjectSel,
    dyObjectSel, &rgbuilt);

  for (i = 0; i < cObjSelRow; i++) {
    iobj = uranLo + i;
    QCheckBox *pcbShow = (QCheckBox *)PwRcFindIdxQt(rgbuilt, "dxOs", i+1);
    QComboBox *pcbDef = (QComboBox *)PwRcFindIdxQt(rgbuilt, "dcOs", i+1);
    QLineEdit *peName = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "deOs", i+1);
    rgpcbShow.append(pcbShow); rgpcbDef.append(pcbDef);
    rgpeName.append(peName);

    if (pcbShow != NULL)
      pcbShow->setChecked(!ignore[iobj]);
    if (peName != NULL)
      peName->setText(StrSzQt(szObjDisp[iobj]));
    // Remember it, so OK can tell a name the user typed from one that is
    // simply the old body's name sitting there untouched.
    rgstrName0.append(peName != NULL ? peName->text() : QString());

    // Every addItem() has to precede setEditText(): adding the first item
    // resets the current index and silently overwrites the line edit.
    if (pcbDef != NULL) {
      pcbDef->setEditable(fTrue);
      for (j = 0; j < cObjSel; j++)
        pcbDef->addItem(rgObjSel[j].szName);
      // The body, or the midpoint as A/B: SzObjSelDef() knows both.
      SzObjSelDef(S(sz), iobj);
      pcbDef->setEditText(StrSzQt(sz));
      // What the field opened with, for the tab-away auto-show: only a
      // definition the user typed over counts as entered.
      rgstrDef0.append(pcbDef->currentText());
      rgstrDefLook.append(pcbDef->currentText());
    } else {
      rgstrDef0.append(QString());
      rgstrDefLook.append(QString());
    }
  }

  // The three buttons leave the tab order: the grid cycles through
  // itself, and Enter still activates OK, the default button, wherever
  // focus sits -- Lookup Names and Cancel are the mouse's.
  for (int n = 0; n < 3; n++) {
    QPushButton *ppb = (QPushButton *)PwRcFindQt(rgbuilt,
      n == 0 ? "IDOK" : n == 1 ? "IDCANCEL" : "dbOs_l");
    if (ppb != NULL)
      ppb->setFocusPolicy(Qt::NoFocus);
  }
  // Leaving a definition box whose text the user typed over checks its
  // row's show box: enter a body number, Tab, and the object is both
  // named and shown, without touching the boxes at the end. "Entered"
  // means changed, not merely filled -- the rows open showing the bodies
  // they already hold, and wading through those should not silently
  // re-show hidden ones. Each text is acted on once, so a box unchecked
  // again afterwards stays unchecked.
  auto fnShowTyped = [&rgpcbDef, &rgpcbShow, &rgstrDef0](int i) {
    if (rgpcbDef[i] == NULL || rgpcbShow[i] == NULL)
      return;
    QString str1 = rgpcbDef[i]->currentText().trimmed();
    if (!str1.isEmpty() && str1 != rgstrDef0[i].trimmed()) {
      rgpcbShow[i]->setChecked(fTrue);
      rgstrDef0[i] = str1;
    }
  };
  // Tab walks down the columns, not across the rows: the definition
  // boxes are what the user types body numbers into -- type a number,
  // Tab, type the next one -- then the names, then the show boxes, and
  // round to the top of the definitions again.
  {
    QList<QWidget *> rgpwDefs, rgpwNames, rgpwShows;

    for (i = 0; i < cObjSelRow; i++) {
      if (rgpcbDef[i] != NULL)
        rgpwDefs << rgpcbDef[i];
      if (rgpeName[i] != NULL)
        rgpwNames << rgpeName[i];
      if (rgpcbShow[i] != NULL)
        rgpwShows << rgpcbShow[i];
    }
    if (!rgpwDefs.isEmpty()) {
      TabColumnsQt *ptab = new TabColumnsQt(rgpwDefs,
        rgpwNames.isEmpty() ? NULL : rgpwNames.first(),
        rgpwShows.isEmpty() ? NULL : rgpwShows.last(), &dlg,
        fnShowTyped);
      for (QWidget *pw : rgpwDefs)
        pw->installEventFilter(ptab);
      // Tab is one way out of a box and not the only one. A body typed
      // and finished with Enter, or with a click somewhere else, or
      // picked from the list, is entered just the same -- and left to
      // the Tab key alone it changed a hidden slot's body and kept it
      // hidden, which reads as the dialog having done nothing.
      for (i = 0; i < cObjSelRow; i++) {
        if (rgpcbDef[i] == NULL)
          continue;
        QObject::connect(rgpcbDef[i]->lineEdit(),
          &QLineEdit::editingFinished, &dlg,
          [fnShowTyped, i]() { fnShowTyped(i); });
        QObject::connect(rgpcbDef[i],
          QOverload<int>::of(&QComboBox::activated), &dlg,
          [fnShowTyped, i](int) { fnShowTyped(i); });
      }
    }
    if (!rgpwNames.isEmpty()) {
      TabColumnsQt *ptab = new TabColumnsQt(rgpwNames,
        rgpwShows.isEmpty() ? NULL : rgpwShows.first(),
        rgpwDefs.isEmpty() ? NULL : rgpwDefs.last(), &dlg);
      for (QWidget *pw : rgpwNames)
        pw->installEventFilter(ptab);
    }
    if (!rgpwShows.isEmpty()) {
      // The show column hands off to OK both ways: forward out of its
      // bottom, backward out of OK into its bottom. Without the forward
      // one a Tab held down cycled straight into a dead end there --
      // the filter consumed the key with nowhere to send it.
      TabColumnsQt *ptab = new TabColumnsQt(rgpwShows,
        rgpwDefs.isEmpty() ? NULL : rgpwDefs.first(),
        rgpwNames.isEmpty() ? NULL : rgpwNames.last(), &dlg);
      for (QWidget *pw : rgpwShows)
        pw->installEventFilter(ptab);
    }
  }
  QPushButton *ppbLookup = (QPushButton *)PwRcFindQt(rgbuilt, "dbOs_l");
  if (ppbLookup != NULL)
    QObject::connect(ppbLookup, &QPushButton::clicked, &dlg,
      [&rgpeName, &rgpcbDef, &rgstrName0, &rgstrDefLook]() {
      char szT[cchSzMax], szD[cchSzMax + cchSzDef];
      int i2;

      for (i2 = 0; i2 < cObjSelRow; i2++) {
        if (rgpeName[i2] == NULL || rgpcbDef[i2] == NULL)
          continue;
        // Every row whose name is not the user's own, not just the blank
        // ones. Windows' Custom Objects dialog only fills a name that is
        // empty or "???"; here the button's whole point is turning what
        // is in the definition box into a name -- type 52872, press it,
        // get Okyrhoe -- and skipping every row that already had a name
        // made it look like the button did nothing at all. But a name the
        // user typed, or their own label on a row they have not changed,
        // stays: FObjSelNameKept().
        QByteArray baDef = BaStrQt(rgpcbDef[i2]->currentText());
        QByteArray baName = BaStrQt(rgpeName[i2]->text());
        QByteArray baName0 = BaStrQt(rgstrName0[i2]);
        QByteArray baDef0 = BaStrQt(rgstrDefLook[i2]);

        if (FObjSelNameKept(baName.constData(), baName0.constData(),
          baDef.constData(), baDef0.constData()))
          continue;
        ObjSelLookup(S(szT), S(szD), baDef.constData());
        if (szD[0] != chNull)
          rgpcbDef[i2]->setEditText(szD);
        rgpeName[i2]->setText(StrSzQt(szT));
        // What the button wrote is not the user's typing, to it or to OK.
        rgstrName0[i2] = rgpeName[i2]->text();
        rgstrDefLook[i2] = rgpcbDef[i2]->currentText();
      }
    });

  RcWireOkCancelQt(&dlg, rgbuilt);

  // Validate every row before writing any of it, so a bad entry leaves the
  // previous settings alone rather than applying half of them -- and
  // BEFORE the dialog closes, as Windows' EnsureN() does by returning
  // without EndDialog(). Validating after exec() threw away every edit in
  // all eighteen rows over one typo in one of them. The box at fault takes
  // the focus with its text selected, so the message has a referent.
  auto fnValidate = [&]() -> flag {
    int i2, j2, k2;

    for (i2 = 0; i2 < cObjSelRow; i2++) {
      if (rgpcbDef[i2] == NULL)
        continue;
      QByteArray ba = BaStrQt(rgpcbDef[i2]->currentText());
      QString strBad;

      // A slash means a midpoint, and the slot keeps whatever body it had:
      // -Fm moves a position, it does not change what the object is.
      rgforce[i2] = 0.0;
      if (FObjSelMidPair(ba.constData(), &j2, &k2)) {
        if (FItem(j2) && FItem(k2)) {
          rgforce[i2] = ForceMid(j2, k2);
          ObjDefGet(uranLo + i2, &rgod[i2]);
          continue;
        }
        strBad = "A midpoint needs two objects this chart has, written as "
          "\"Sun/Moo\" or \"7066/90482\".";
      } else if (!FObjSelParse(ba.constData(), &rgod[i2]) ||
        !FValidCustom(rgod[i2].nObj, rgod[i2].nTyp))
        strBad = StrBodyErrorQt(rgpcbDef[i2]->currentText());
      if (!strBad.isEmpty()) {
        rgpcbDef[i2]->setFocus(Qt::OtherFocusReason);
        rgpcbDef[i2]->lineEdit()->selectAll();
        QMessageBox::warning(&dlg, szAppName, strBad);
        return fFalse;
      }
    }
    return fTrue;
  };
  QPushButton *ppbOK = (QPushButton *)PwRcFindQt(rgbuilt, "IDOK");
  if (ppbOK != NULL) {
    QObject::disconnect(ppbOK, &QPushButton::clicked, &dlg,
      &QDialog::accept);
    QObject::connect(ppbOK, &QPushButton::clicked, &dlg,
      [&dlg, &rgpcbDef, fnShowTyped, fnValidate]() {
      // OK is out of the focus chain, so a click on it takes the focus
      // from nothing and the box being typed in never reports it was
      // left. Count it as left here.
      for (int i2 = 0; i2 < rgpcbDef.size(); i2++)
        if (rgpcbDef[i2] != NULL && (rgpcbDef[i2]->hasFocus() ||
          rgpcbDef[i2]->lineEdit()->hasFocus()))
          fnShowTyped(i2);
      if (fnValidate())
        dlg.accept();
    });
  }
  PrepareDialogQt(&dlg);
  FocusDialogQt(PwRcFindIdxQt(rgbuilt, "dcOs", 1));
  if (dlg.exec() != QDialog::Accepted)
    return;

  for (i = 0; i < cObjSelRow; i++) {
    iobj = uranLo + i;
    rgTypSwissSav[i] = rgTypSwiss[iobj - custLo];
    rgObjSwissSav[i] = rgObjSwiss[iobj - custLo];
    rgforceSav[i] = force[iobj];
    // The store and the glyph rule are ObjDefSet()'s.
    ObjDefSet(iobj, &rgod[i]);
    force[iobj] = rgforce[i];
    if (rgpcbShow[i] != NULL)
      ignore[iobj] = !rgpcbShow[i]->isChecked();
    if (rgpeName[i] != NULL) {
      // What the row ends up called is SzObjSelRowName()'s, shared with
      // Windows: a typed name is kept, an untouched or emptied one
      // follows the definition.
      char szT[cchSzMax];
      QByteArray baName = BaStrQt(rgpeName[i]->text());
      QByteArray baName0 = BaStrQt(rgstrName0[i]);
      SzObjSelRowName(S(szT), baName.constData(), baName0.constData(),
        &rgod[i], rgforce[i], rgTypSwissSav[i], rgObjSwissSav[i],
        rgforceSav[i]);
      QString str = StrSzQt(szT);
      QByteArray ba = BaStrQt(str);
      SetObjDisp(iobj, ba.constData());
    }
  }

  // The Show boxes just changed which categories have anything in them,
  // so re-derive us.fUranian/us.fDwarf and their menu checks the way the
  // restriction dialogs do.
  AdjustRestrictions();
  SyncRestrictMenuQt();
  RecastAndRedrawQt();
}


// Star customization, equivalent to Windows' DlgCustomS: rename any fixed
// star's display name, and optionally override which catalog star it
// looks up in the Swiss Ephemeris star list.

// "Lookup Names" in the star dialog (dbCu_l in Windows' DlgCustomS): for
// every row whose display name is blank or still the unknown placeholder,
// check the definition against the ephemeris and name the row after what
// came back, or mark it unknown. The object dialog's equivalent is
// LookupCustomNamesQt() above; this one tests a star catalog name rather
// than an object definition.
static void LookupStarNamesQt(QVector<QLineEdit *> &rgpeName,
  QVector<QLineEdit *> &rgpeDef)
{
#ifdef SWISS
  char sz[cchSzMax];
  int i;

  for (i = 0; i < rgpeName.size() && i < rgpeDef.size(); i++) {
    if (rgpeName[i] == NULL || rgpeDef[i] == NULL)
      continue;
    QByteArray baName = BaStrQt(rgpeName[i]->text());
    if (baName.size() > 0 && !FEqSz(baName.constData(), szObjUnknown))
      continue;
    QByteArray baDef = BaStrQt(rgpeDef[i]->text());
    sprintf2(S(sz), "%.*s", cchSzMax-1, baDef.constData());
    if (!SwissTestStar(sz))
      sprintf2(S(sz), "%s", szObjUnknown);
    rgpeName[i]->setText(StrSzQt(sz));
  }
#endif
}


// Fixed Star Customization, transcribed from dlgCustomS.

void ShowCustomStarDialogQt()
{
  QDialog dlg(gi.qwind);
  QVector<RCBUILT> rgbuilt;
  QVector<QLineEdit *> rgpeName, rgpeDef;
  int i, k;

  dlg.setWindowTitle(szTitleCustomS);
  RcBuildDialogQt(&dlg, rgctlCustomS, cctlCustomS, dxCustomS, dyCustomS,
    &rgbuilt);
  for (i = starLo; i <= starHi; i++) {
    k = i - starLo + 1;
    QLineEdit *peName = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "den", k);
    QLineEdit *peDef = (QLineEdit *)PwRcFindIdxQt(rgbuilt, "ded", k);
    rgpeName.append(peName);
    rgpeDef.append(peDef);
    if (peName != NULL)
      peName->setText(StrSzQt(szObjDisp[i]));
    if (peDef != NULL)
      peDef->setText(StrSzQt(FSzSet(szStarCustom[k]) ? szStarCustom[k] :
        (*szStarNameSwiss[k] ? szStarNameSwiss[k] : szObjName[i])));
  }

  QPushButton *ppbLookup = (QPushButton *)PwRcFindQt(rgbuilt, "dbCu_l");
  if (ppbLookup != NULL)
    QObject::connect(ppbLookup, &QPushButton::clicked, &dlg,
      [&rgpeName, &rgpeDef]() { LookupStarNamesQt(rgpeName, rgpeDef); });
  RcWireOkCancelQt(&dlg, rgbuilt);
  PrepareDialogQt(&dlg);
  if (dlg.exec() != QDialog::Accepted)
    return;

  for (i = starLo; i <= starHi; i++) {
    int row = i - starLo;
    k = i - starLo + 1;
    QByteArray baName = BaStrQt(rgpeName[row]->text());
    SetObjDisp(i, baName.constData());
    QByteArray baDef = BaStrQt(rgpeDef[row]->text());
    FCloneSz(FEqSz(baDef.constData(),
      *szStarNameSwiss[k] ? szStarNameSwiss[k] : szObjName[i]) ?
      NULL : baDef.constData(), &szStarCustom[k]);
  }
  RecastAndRedrawQt();
}

#endif // QT

/* qtdialog.cpp */
