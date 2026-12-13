/*
** Astrolog (Version 8.00) File: io.cpp
**
** IMPORTANT NOTICE: Astrolog and all chart display routines and anything
** not enumerated below used in this program are Copyright (C) 1991-2026 by
** Walter D. Pullen (Astara@msn.com, http://www.astrolog.org/astrolog.htm).
** Permission is granted to freely use, modify, and distribute these
** routines provided these credits and notices remain unmodified with any
** altered or distributed versions of the program.
**
** The main ephemeris databases and calculation routines are from the
** library SWISS EPHEMERIS and are programmed and copyright 1997-2008 by
** Astrodienst AG. Use of that source code is subject to license for Swiss
** Ephemeris Free Edition at https://www.astro.com/swisseph/swephinfo_e.htm.
** This copyright notice must not be changed or removed by any user of this
** program.
**
** Additional ephemeris databases and formulas are from the calculation
** routines in the program PLACALC and are programmed and Copyright (C)
** 1989,1991,1993 by Astrodienst AG and Alois Treindl (alois@astro.ch). The
** use of that source code is subject to regulations made by Astrodienst
** Zurich, and the code is not in the public domain. This copyright notice
** must not be changed or removed by any user of this program.
**
** The original planetary calculation routines used in this program have
** been copyrighted and the initial core of this program was mostly a
** conversion to C of the routines created by James Neely as listed in
** 'Manual of Computer Programming for Astrologers', by Michael Erlewine,
** available from Matrix Software.
**
** Atlas composed using data from https://www.geonames.org/ licensed under a
** Creative Commons Attribution 4.0 License. Time zone changes composed using
** public domain TZ database: https://data.iana.org/time-zones/tz-link.html
**
** The PostScript code within the core graphics routines are programmed
** and Copyright (C) 1992-1993 by Brian D. Willoughby (brianw@sounds.wa.com).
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
** Initial programming 8/28-30/1991.
** X Window graphics initially programmed 10/23-29/1991.
** PostScript graphics initially programmed 11/29-30/1992.
** Last code change made 5/28/2026.
*/

#include "astrolog.h"
#include <sys/stat.h>
#include <string.h>
#ifdef PC
#include <io.h>
#else
#include <dirent.h>
#endif


// Does a directory exist? <sys/stat.h> is one of the few POSIX-named
// headers Windows really does ship, on both MSVC and mingw, so this needs
// no #ifdef. Used to keep directories that cannot match anything out of
// the ephemeris search path, which is a fixed-size string with a hard
// limit -- see SwissEnsurePath().

flag FDirExists(CONST char *szDir)
{
  struct stat st;

  if (!FSzSet(szDir))
    return fFalse;
  return stat(szDir, &st) == 0 && (st.st_mode & S_IFDIR) != 0;
}


// Does a plain file exist? Same reasoning and the same header as above.
// SwissEnsurePath() uses it to ask a candidate directory whether it
// actually holds an ephemeris, instead of handing Swiss every directory
// that might and letting it find out.

flag FFileExists(CONST char *szFile)
{
  struct stat st;

  if (!FSzSet(szFile))
    return fFalse;
  return stat(szFile, &st) == 0 && (st.st_mode & S_IFDIR) == 0;
}


/*
******************************************************************************
** File IO Routines.
******************************************************************************
*/

// The directory holding the Astrolog executable, ending in its separator,
// or "" when it is not known. FileOpen() below, SwissEnsurePath() and the
// Prometheia source all resolve a relative -Yi directory against it.

void GetExeDir(char *sz, int cch)
{
  char *pch;

#ifdef WIN
  GetModuleFileName(wi.hinst, sz, cch);
#elif defined(PC)
  // The Qt build and WCLI on Windows: not WIN, but windows.h is here (PC),
  // so ask Windows for the module's path as WIN does. argv[0] is whatever
  // the user typed -- "astrolog" from a terminal elsewhere, found on PATH
  // or by App Paths -- and gave no directory at all.
  if (GetModuleFileNameA(NULL, sz, (DWORD)cch) == 0)
    sprintf2(sz, cch, "%s", is.szProgName != NULL ? is.szProgName : "");
#else
  sprintf2(sz, cch, "%s", is.szProgName != NULL ? is.szProgName : "");
  // A bare name is one the shell found on PATH -- an installed "astrolog"
  // typed at a prompt -- so it is looked up there the same way. Without
  // this the directory came back "" and an installed binary could find
  // none of its data; the wrappers "make install" used to write ran the
  // binary by absolute path, which is the only reason it never showed.
  if (*sz && strchr(sz, chDirSep) == NULL) {
    CONST char *pchPath = getenv("PATH"), *pchEnd;
    char szTry[cchSzMax];

    while (pchPath != NULL && *pchPath) {
      for (pchEnd = pchPath; *pchEnd && *pchEnd != ':'; pchEnd++)
        ;
      if (pchEnd > pchPath) {
        sprintf2(S(szTry), "%.*s%c%s", (int)(pchEnd - pchPath), pchPath,
          chDirSep, sz);
        if (FFileExists(szTry)) {
          sprintf2(sz, cch, "%s", szTry);
          break;
        }
      }
      pchPath = *pchEnd ? pchEnd + 1 : pchEnd;
    }
  }
#endif
  for (pch = sz; *pch; pch++)
    ;
  while (pch > sz && *pch != chDirSep)
    pch--;
  if (*pch == chDirSep)
    pch++;
  *pch = chNull;
}


// The directory the program's own data is in -- ephem/, font/, icons/,
// the shipped astrolog.as -- ending in its separator. The executable's,
// when it holds ephem/: the checkout, the Windows package, the macOS
// app. Otherwise share/astrolog/ beside the executable's own directory,
// which is where "make install" puts the data (QT_GUI_PLAN.md item 292):
// /usr/local/bin/astrolog reads /usr/local/share/astrolog/. And the
// executable's again when neither holds ephem/, so a stray copy behaves
// as it always did. Relative -Yi directories resolve against this, and
// FileOpen() looks here last.

void GetDataDir(char *sz, int cch)
{
  // Each buffer has room for what is appended to the one before it:
  // "share/astrolog/" to a parent, "ephem" to a probe.
  static char szData[cchSzMax + 32];
  static flag fKnown = fFalse;
  char szExe[cchSzMax], szParent[cchSzMax + 32], szProbe[cchSzMax + 48],
    *pch;

  if (!fKnown) {
    GetExeDir(S(szExe));
    sprintf2(S(szData), "%s", szExe);
    sprintf2(S(szProbe), "%sephem", szExe);
    if (*szExe && !FDirExists(szProbe)) {
      // The parent of the executable's directory: drop its trailing
      // separator and its last component, so the path names
      // /usr/local/share and not /usr/local/bin/../share.
      sprintf2(S(szParent), "%s", szExe);
      for (pch = szParent + CchSz(szParent) - 1; pch > szParent &&
        *pch == chDirSep; pch--)
        *pch = chNull;
      while (pch > szParent && *pch != chDirSep)
        pch--;
      if (*pch == chDirSep) {
        pch[1] = chNull;
        sprintf2(SO(pch + 1, szParent), "share%castrolog%c", chDirSep,
          chDirSep);
        sprintf2(S(szProbe), "%sephem", szParent);
        if (FDirExists(szProbe))
          sprintf2(S(szData), "%s", szParent);
      }
    }
    // Known once the program's name is: GetExeDir() before main() has set
    // it would answer "" for good.
    fKnown = is.szProgName != NULL;
  }
  sprintf2(sz, cch, "%s", szData);
}


// A -Yi directory as every search uses it: one starting with a letter or
// digit (and not a drive letter) is relative to the program's DATA
// directory (GetDataDir(): the executable's, but for an installed copy),
// not the working directory; anything else is taken as given.
// Two readers resolving it two ways is how the Swiss files and the
// Prometheia kernels came to be looked for in different places under the
// same setting.

void SzPathDirAbs(CONST char *szDir, char *sz, int cch)
{
  char szExe[cchSzMax];

  if ((FCapCh(*szDir) || FUncapCh(*szDir) || FNumCh(*szDir)) &&
    !(szDir[1] == ':')) {
    GetDataDir(S(szExe));
    sprintf2(sz, cch, "%s%s", szExe, szDir);
  } else
    sprintf2(sz, cch, "%s", szDir);
}


// Open the file indicated by the given string and return the file's stream
// pointer, or NULL if the file couldn't be found or opened. All parts of the
// program which open files to read call this routine. We look in several
// various locations and directories for the file before giving up.

FILE *FileOpen(CONST char *szFile, int nFileMode, char *szPath,
  int cchPath)
{
  FILE *file;
  char szFileT[cchSzMax], szExe[cchSzMax], szData[cchSzMax], sz[cchSzLine],
    szMode[3], *pch;
  CONST char *pch2;
#ifdef ENVIRON
  char *env;
#endif
  int i, j;

  // Some file types we want to open as binary instead of Ascii.
  sprintf2(S(szMode), "r%s", nFileMode >= 2 ? "b" : "");
  // The directories of the executable and of its data, which differ only
  // for an installed copy (GetDataDir()).
  GetExeDir(S(szExe));
  GetDataDir(S(szData));

  for (i = 0; i <= 1; i++) {
    if (i <= 0)
      sprintf2(S(szFileT), "%s", szFile);
    else {
      if (nFileMode > 1)
        break;
      sprintf2(S(szFileT), "%s.as", szFile);
    }

    // First look for the file in the directory of the Astrolog executable.
    sprintf2(S(sz), "%s", szExe);
    for (pch = sz; *pch; pch++)
      ;
    sprintf2(SO(pch, sz), "%s", szFileT);
    file = fopen(sz, szMode);
    if (file != NULL)
      goto LDone;

    // Next look for the file in the current directory.
    sprintf2(S(sz), "%s", szFileT);
    file = fopen(sz, szMode);
    if (file != NULL)
      goto LDone;

    // Next look in the directories indicated by the -Yi switch.
    for (j = 0; j < 10; j++) {
      pch = us.rgszPath[j];
      if (FSzSet(pch)) {
        if ((FCapCh(*pch) || FUncapCh(*pch) || FNumCh(*pch)) &&
          !(pch[1] == ':')) {
          // If dir is relative path, then prepend the program's data
          // directory, which is the executable's but for an installed copy.
          sprintf2(S(sz), "%s", szData);
          for (pch = sz; *pch; pch++)
            ;
        } else
          pch = sz;
        sprintf2(SO(pch, sz), "%s%c%s", us.rgszPath[j], chDirSep,
          szFileT);
        file = fopen(sz, szMode);
        if (file != NULL)
          goto LDone;
      }
    }

#ifdef ENVIRON
    // Next look for the file in the directory indicated by the version
    // specific system environment variable.
    sprintf2(S(sz), "%s%s", ENVIRONVER, szVerCore);
    env = getenv(sz);
    if (FSzSet(env)) {
      sprintf2(S(sz), "%s%c%s", env, chDirSep, szFileT);
      file = fopen(sz, szMode);
      if (file != NULL)
        goto LDone;
    }

    // Next look in the directory in the general environment variable.
    env = getenv(ENVIRONALL);
    if (FSzSet(env)) {
      sprintf2(S(sz), "%s%c%s", env, chDirSep, szFileT);
      file = fopen(sz, szMode);
      if (file != NULL)
        goto LDone;
    }

    // Next look in directory in the version prefix environment variable.
    env = getenv(ENVIRONVER);
    if (FSzSet(env)) {
      sprintf2(S(sz), "%s%c%s", env, chDirSep, szFileT);
      file = fopen(sz, szMode);
      if (file != NULL)
        goto LDone;
    }
#endif

    // Next look in one of several compile time specified directories.
    pch2 = (nFileMode == 0 ? DEFAULT_DIR :
      (nFileMode == 1 ? CHART_DIR : EPHE_DIR));
    if (FSzSet(pch2)) {
      sprintf2(S(sz), "%s%c%s", pch2, chDirSep, szFileT);
      file = fopen(sz, szMode);
      if (file != NULL)
        goto LDone;
    }

    // Finally the program's own data, when it is not beside the
    // executable: an installed copy's share/astrolog/. LAST, so a user's
    // own astrolog.as -- in the working directory, or on a -Yi path --
    // wins over the one shipped there, which nobody but root can edit.
    if (!FEqSz(szData, szExe)) {
      sprintf2(S(sz), "%s%s", szData, szFileT);
      file = fopen(sz, szMode);
      if (file != NULL)
        goto LDone;
    }
  }

  if (file == NULL && FOdd(nFileMode)) {
    // If file was never found, print an error (unless we were looking for a
    // certain file type, e.g. the optional astrolog.as file).
    sprintf2(S(sz), "File '%s' not found.", szFile);
    PrintError(sz);
  }

LDone:
  if (file != NULL && szPath != NULL) {
    sprintf2(szPath, cchPath, "%s", sz);
    fclose(file);
  }
  return file;
}


// Read an 8 bit byte from a file.

byte BRead(FILE *file)
{
  return getc(file);
}


// Read a 16 bit word from a file.

word WRead(FILE *file)
{
  byte b1, b2;

  b1 = getbyte(); b2 = getbyte();
  return WFromBB(b1, b2);
}


// Read a 32 bit long from a file.

dword LRead(FILE *file)
{
  byte b1, b2, b3, b4;

  b1 = getbyte(); b2 = getbyte(); b3 = getbyte(); b4 = getbyte();
  return LFromWW(WFromBB(b1, b2), WFromBB(b3, b4));
}


// Write a string to a file with any double quotes converted to single
// quotes, so it can be embedded in a double-quoted parameter field of a
// chart file without breaking the format. Nothing is written for a null
// or empty string. This is the one home for the escape loop that
// FOutputData and FOutputChartList each used to hand-roll around every
// name and location they wrote.

void PrintQuotedSz(FILE *file, CONST char *sz)
{
  CONST char *pch;

  if (sz == NULL)
    return;
  for (pch = sz; *pch; pch++)
    putc(*pch != '"' ? *pch : '\'', file);
}


// Write a string setting as one quoted parameter that reads back exactly.
// Quoted with " unless the text holds a ", in which case with ' -- the
// command line parser honours either (NParseCommandLine() ends a quoted
// word at its own quote character followed by a space or punctuation), and
// it is the rule the AstroExpression writer already used. Only text holding
// both cannot be quoted exactly: its double quotes are written as single
// ones, as chart files always have, so the line still loads and the lines
// after it are not lost with it. A setting's text was written between bare
// double quotes before, and one holding " followed by a space or
// punctuation ended the parameter early and stopped the whole file loading
// at that line.

void PrintQuotedParamSz(FILE *file, CONST char *sz)
{
  CONST char *pch;
  flag fDouble = fFalse, fSingle = fFalse;

  sz = SzSet(sz);
  for (pch = sz; *pch; pch++) {
    fDouble |= (*pch == '"');
    fSingle |= (*pch == '\'');
  }
  if (fDouble && !fSingle) {
    putc('\'', file); fputs(sz, file); putc('\'', file);
    return;
  }
  putc('"', file);
  PrintQuotedSz(file, sz);
  putc('"', file);
}


// Read one line from a file into the given buffer: skip any leading
// control characters (collapsing blank lines and line ends), then copy
// characters until the next control character or the buffer is full,
// whichever comes first. A longer line's remainder stays in the stream
// and reads as the next line -- the callers' formats all treat such a
// tail as a bad line, rather than losing it silently. Returns fFalse
// once the file is exhausted before any content. This and the fgets
// reader below are the one home for the fixed-buffer line reading the
// import parsers used to hand-roll each their own way (the switch file
// reader is the deliberate exception: its buffer realloc-grows).

flag FReadSzLineSkip(FILE *file, char *szLine, int cchLine)
{
  char ch = chNull;
  int i;

  while (!feof(file) && (ch = getc(file)) < ' ')
    ;
  if (feof(file))
    return fFalse;
  for (szLine[0] = ch, i = 1; i < cchLine-1 && !feof(file) &&
    (uchar)(szLine[i] = getc(file)) >= ' '; i++)
    ;
  szLine[i] = chNull;
  return fTrue;
}


// Read one line from a file into the given buffer with fgets, stripping
// the line end and any other trailing whitespace. Unlike the reader
// above this does deliver empty lines, which some formats use as state
// separators. Returns fFalse only when nothing was delivered; a final
// line with no line end of its own is delivered like any other, and the
// next call returns fFalse.

flag FReadSzLineTrim(FILE *file, char *szLine, int cchLine)
{
  char *pch;

  if (fgets(szLine, cchLine, file) == NULL)
    return fFalse;
  for (pch = szLine; *pch; pch++)
    ;
  while (pch > szLine && pch[-1] <= ' ')
    *(--pch) = chNull;
  return fTrue;
}


// This is Astrolog's generic file processing routine, which handles chart
// info files, position files, and config files. Given a file name or a file
// handle, run through each line as a series of command switches.

flag FProcessSwitchFile(CONST char *szFile, FILE *file)
{
  char rgchLine[cchSzLine], *argv[MAXSWITCHES], *szLine = rgchLine, *szNew, ch;
  int argc, cchLine = cchSzLine, i;
  flag fHaveFile, fRet = fFalse, fDepth = fFalse;
  PARSECTX ctx;

  // A settings file can include another with -i, and nothing stopped one
  // from including ITSELF, or two from including each other. That is
  // unbounded recursion, and each level costs a cchSzLine line buffer
  // plus a MAXSWITCHES argv on this frame, so the stack runs out quickly:
  // a file whose only content is "-i <its own name>" segfaults, and so do
  // two files naming each other.
  //
  // Refused with a warning at a depth no honest file reaches. Counted
  // around the whole body rather than at the -i switch, so it bounds
  // every route back in here, and decremented on every exit path --
  // which is why the increment sits after the early returns above it and
  // the decrement is at LDone.
  static int cFileDepth = 0;

#ifdef QT
  // Graphics mode is view state in a GUI build, not a setting, so a
  // settings file does not get to change it here. The Qt window is created
  // inside FActionX(), which Action() only reaches when us.fGraphics is
  // set, so a file saved while a text chart was displayed carries "_X" and
  // the next "astrolog-qt -i <file>" prints nothing and exits. Windows
  // cannot hit this: WinMain() brings its window up before Action() runs,
  // and us.fGraphics only picks the renderer inside it.
  //
  // Saved and restored around the whole body, so a nested -i restores what
  // its own caller had. A command line "_X" still works -- that is not a
  // file, and it is what the startup probes in run-qt-tests.sh use to run
  // this build to completion with no window.
  flag fGraphicsSav = us.fGraphics;
#endif

  // Open a file if don't already have one.
  if (!FOpenFileArg(szFile, &file, &fHaveFile))
    goto LDone;
  if (cFileDepth >= cFileDepthMax) {
    sprintf2(S(rgchLine), "Settings files are nested more than %d deep at "
      "'%s', which usually means a file includes itself.", cFileDepthMax,
      szFile);
    PrintWarning(rgchLine);
    goto LDone;
  }
  cFileDepth++;
  fDepth = fTrue;
  // The context is how payload switches (-YY and family) read the rest
  // of this file. It lives on this stack frame, so a file included with
  // -i from inside another file can't disturb the outer file's channel
  // -- the failure the old global is.fileIn invited.
  ctx.fileIn = file;
  ctx.szSource = szFile;

  // All files have to begin with the -@ switch file type identifier.
  ch = getc(file); ungetc(ch, file);
  if (ch != '@') {
    sprintf2(S(rgchLine),
      "The command file '%s' is not in any valid format (character %d).",
      szFile, (int)ch);
    PrintWarning(szLine);
    goto LDone;
  }

  // Read the file one line at a time.
  loop {
    while (!feof(file) && (ch = getbyte()) < ' ')
      ;
    if (feof(file))
      break;
    for (szLine[0] = ch, i = 1; !feof(file); i++) {
      if (i >= cchLine-1) {
        // Double the size of the buffer if the line overfills it.
        szNew = (char *)RgReallocate(szLine, cchLine, sizeof(char), cchLine*2,
          "line");
        if (szNew == NULL)
          goto LDone;
        if (szLine != rgchLine)
          DeallocateP(szLine);
        szLine = szNew;
        cchLine *= 2;
      }
      ch = getbyte();
      if (!((uchar)ch >= ' ' || ch == chTab))
        break;
      szLine[i] = ch;
    }
    if (ch != '\n')
      ch = getbyte();
    // Windows Notepad files sometimes have character 255 at end of file.
    if (i > 0 && (uchar)szLine[i-1] == 255)
      i--;
    szLine[i] = chNull;
    argc = NParseCommandLine(szLine, argv);
    if (!FProcessSwitches(argc, argv, &ctx))
      goto LDone;
  }
  fRet = fTrue;

LDone:
#ifdef QT
  us.fGraphics = fGraphicsSav;
#endif
  if (fDepth)      // Only if this call actually took a level.
    cFileDepth--;
  if (szLine != rgchLine)
    DeallocateP(szLine);
  if (!fHaveFile && file != NULL)
    fclose(file);
  return fRet;
}


// Take the current chart information, and write it out to the file as
// indicated by the -o switch. This is only executed at the end of program
// execution if the -o switch is in effect.

flag FOutputData(void)
{
  char sz[cchSzMax];
  FILE *file;
  int i, j, iMax;
  real rT;

  if (us.fNoWrite)
    return fFalse;

  // Write other file formats if -od, -ol, -oa, -oq, or -ox is in effect.
  if (us.nWriteFormat == 'd')
    return FOutputSettings();
  else if (us.nWriteFormat == 'l')
    return FOutputChartList();
  else if (us.nWriteFormat == 'a')
    return FOutputAAFFile();
  else if (us.nWriteFormat == 'q')
    return FOutputQuickFile();
  else if (us.nWriteFormat == 'c')
    return FOutputCalendarFile();
#ifdef SWISSGRAPH
  else if (us.nWriteFormat == 'x')
    return FOutputDaedalusStar();
#endif

  file = fopen(is.szFileOut, "w");  // Create and open the file for output.
  if (file == NULL) {
    sprintf2(S(sz), "File '%s' can not be created.", is.szFileOut);
    PrintError(sz);
    return fFalse;
  }
  if (us.nWriteFormat != '0') {

    // Write the chart information to the file.

    if (Mon < 1) {
      fclose(file);
      PrintError("Can't output chart with no time/space to file.");
      return fFalse;
    }
    if (us.fWriteOld) {
      fprintf(file, "%d\n%d\n%d\n%.2f\n%.2f\n%.2f\n%.2f\n", Mon, Day, Yea,
        DegToDec(Tim), DegToDec(GetOffsetCI(&ciMain)),
        DegToDec(Lon), DegToDec(Lat));
    } else {
      fprintf(file, "@AI%s  ; %s chart info.\n", szVerCore, szAppName);
      // chSwitchFile, not chSwitch: the file always says '/', whichever
      // platform wrote it. See the macro in astrolog.h.
      i = us.fAnsiChar;
      us.fAnsiChar = fFalse;
      fprintf(file, "%cqb %.3s %d %d %s %s ", chSwitchFile, szMonth[Mon],
        Day, Yea, SzTim(Tim), Dst == 0.0 ? "ST" : (Dst == 1.0 ? "DT" :
        Dst == dstAuto ? "Autodetect" : SzZone(Dst)));
      fprintf(file, "%s %s\n", SzZone(Zon), SzLocation(Lon, Lat));
      // Don't want double quotes within double quoted string parameters.
      fprintf(file, "%czi \"", chSwitchFile);
      PrintQuotedSz(file, ciMain.nam);
      fprintf(file, "\" \"");
      PrintQuotedSz(file, ciMain.loc);
      fprintf(file, "\"\n");
      us.fAnsiChar = i;
    }
  } else {

    // However, if the -o0 switch is in effect, then write the actual
    // positions of the planets and houses to the file instead.

    if (us.fWriteOld) {
      for (i = 1; i <= oNorm; i++) {
        j = (int)planet[i];
        fprintf(file, "%.3s: %2d %2d %10.7f\n", szObjName[i],
          j%30, j/30+1, RFract(planet[i])*60.0);              // Position
        rT = planetalt[i];
        fprintf(file, "[%c]: %3d %12.8f\n",                   // Altitude
          ret[i] >= 0.0 ? 'D' : chRet, (int)(RSgn(rT)*
          RFloor(RAbs(rT))), (rT-(real)(int)rT)*60.0);        // Retrograde?
        if (i == oNod)
          i = oFor-1;
        else if (i == oFor)
          i = oMC -1;
        else if (i == oMC)
          i = oAsc-1;
        else if (i == oAsc)
          i = oVtx-1;
        else if (i == oVtx)    // Skip minor cusps to write Uranians
          i = us.fUranian ? uranLo-1 : cObj;
      }
      for (i = 1; i <= cSign/2; i++) {    // Write first six cusp positions
        j = (int)chouse[i];
        fprintf(file, "H_%c: %2d %2d %10.7f\n",
          'a'+i-1, j%30, j/30+1, RFract(chouse[i])*60.0);
      }

    } else {
      fprintf(file, "@AP%s  ; %s chart positions.\n", szVerCore, szAppName);
      // Don't want double quotes within double quoted string parameters.
      fprintf(file, "%czi \"", chSwitchFile);
      PrintQuotedSz(file, ciMain.nam);
      fprintf(file, "\" \"");
      PrintQuotedSz(file, ciMain.loc);
      fprintf(file, "\"\n");
      iMax = Max(is.nObj, cuspHi);
      for (i = 0; i <= iMax; i++) if (!ignore[i] || FCusp(i)) {
        fprintf(file, "%cYF ", chSwitchFile);
        fprintf(file, i != oUrT && i != oAlr ? "%-4.4s" : "%-6.6s",
          szObjName[i]);
        rT = FBetween(i, cuspLo-1+4, cuspLo-1+9) ?
          chouse[i-(cuspLo-1)] : planet[i];
        j = (int)rT;
        fprintf(file, "%3d %.3s %12.9f,",
          j%30, szSignName[j/30+1], RFract(rT)*60.0);
        rT = planetalt[i] < 0.0 && planetalt[i] > -1.0 ?
          planetalt[i] : RFract(RAbs(planetalt[i]));
        fprintf(file, "%4d %13.9f,", (int)planetalt[i], rT*60.0);
        rT = i > oNorm ? 999.0 : (i == oMoo && !FEphSpeeds() ? 0.0026 :
          PtLen(space[i]));
        fprintf(file, " %13.9f %13.9f\n", ret[i], rT);
      }
    }
  }

  // Now write any extra strings that were on the command line after the -o
  // specification but before the next switch, to the file as comments.

  for (i = 0; i < is.cszComment; i++)
    fprintf(file, "%s%s\n", us.fWriteOld ? "" : "; ", is.rgszComment[i]);
  fclose(file);
  return fTrue;
}


// The "open a file if don't already have one" preamble the chart list
// importers share. Returns FALSE only when it had to open and could not.
// The caller keeps its own "if (!fOpened) goto LDone;" so every cleanup
// stays at its own LDone.

flag FOpenFileArg(CONST char *szFile, FILE **pfile, flag *pfOpened)
{
  *pfOpened = (*pfile != NULL);
  if (!*pfOpened) {
    *pfile = FileOpen(szFile, 0, NULL, 0);
    if (*pfile == NULL)
      return fFalse;
  }
  return fTrue;
}


// The one range check five chart list importers share (AAF, Quick*Chart,
// Astrodatabank, SFText, and FInputData's old-style records). The MM DD YY
// TT SS ZZ OO AA aliases read ciCore, which every caller has just filled.
// Returns TRUE and reports through PrintWarning when anything is out of
// range; szKind names the file kind for the message.

flag FValidCIField(CONST char *szKind)
{
  if (!FValidMon(MM) || !FValidDay(DD, MM, YY) || !FValidYea(YY) ||
    !FValidTim(TT) || !FValidZon(ZZ) || !FValidLon(OO) || !FValidLat(AA)) {
    char szT[cchSzLine];

    sprintf2(S(szT), "Values in %s are out of range.", szKind);
    PrintWarning(szT);
    return fFalse;
  }
  return fTrue;
}


// Load an Astrological Exchange Format (AAF) file into the chart list, given
// a file name or a file handle.

flag FProcessAAFFile(CONST char *szFile, FILE *file)
{
  char szLine[cchSzLine], sz[cchSzLine*2], *pch, *sz1, *sz2;
  int grf;
  flag fHaveFile, fRet = fFalse;

  if (!FOpenFileArg(szFile, &file, &fHaveFile))
    goto LDone;
  do {

  grf = 0;
  while (grf != 3) {
    if (!FReadSzLineSkip(file, szLine, cchSzLine))
      break;
    if (szLine[0] != '#') {
      sprintf2(S(szLine),
        "The AAF file '%s' has a line not starting with '#' (character %d).",
        szFile, (int)szLine[0]);
      PrintWarning(szLine);
      goto LDone;
    }
    if (szLine[1] == ':')  // Skip over comment lines
      continue;

    // Input row #1.
    if (FEqRgch(szLine, "#A93:", 5, fFalse)) {
      sz1 = pch = szLine + 5;
      AdvancePast(',');
      pch[-1] = chNull;
      sz2 = pch;
      AdvancePast(',');
      pch[-1] = chNull;
      if (*sz1 && !FEqSz(sz1, "*"))
        sprintf2(S(sz), "%s %s", sz2, sz1);
      else
        sprintf2(S(sz), "%s", sz2);
      ciCore.nam = SzClone(sz);
      AdvancePast(',');
      DD = NFromSz(pch);
      AdvancePast('.');
      MM = NParseSz(pch, pmMon);
      AdvancePast('.');
      YY = NParseSz(pch, pmYea);
      AdvancePast(',');
      sz1 = pch;
      AdvancePast(',');
      pch[-1] = chNull;
      TT = RParseSz(sz1, pmTim);
      sz1 = pch;
      AdvancePast(',');
      pch[-1] = chNull;
      sz2 = pch;
      // Convert something like "Seattle, WA (USA)" to "Seattle, WA, USA".
      AdvancePast('(');
      if (pch[-1] == '(') {
        pch[-2] = ','; pch[-1] = ' ';
        for (; *pch; pch++)
          if (*pch == ')')
            *pch = chNull;
      }
      if (*sz1)
        sprintf2(S(sz), "%s, %s", sz1, sz2);
      else
        sprintf2(S(sz), "%s", sz2);
      ciCore.loc = SzClone(sz);
      grf |= 1;

    // Input row #2.
    } else if (FEqRgch(szLine, "#B93:", 5, fFalse)) {
      pch = szLine + 5;
      AdvancePast(',');
      AA = RParseSz(pch, pmLon);
      AdvancePast(',');
      OO = RParseSz(pch, pmLat);
      AdvancePast(',');
      ZZ = RParseSz(pch, pmZon);
      AdvancePast(',');
      if (*pch == 'D')         // Double Daylight Saving time
        SS = 2.0;
      else if (*pch == 'L')    // Local Mean Time
        SS = 0.0;
      else
        SS = RParseSz(pch, pmDst);
      grf |= 2;
    } else {
      sprintf2(S(szLine),
        "The AAF file '%s' has a line that can't be parsed.", szFile);
      PrintWarning(szLine);
      goto LDone;
    }
  }
  if (!FValidCIField("AAF file"))
    goto LDone;
  if (!FAppendCIList(&ciCore))
    goto LDone;

  } while (!feof(file));
  fRet = fTrue;
LDone:
  if (!fHaveFile)
    fclose(file);
  return fRet;
}


// Write the current chart information to an Astrological Exchange Format
// (AAF) file, as indicated by the -oa switch.

flag FOutputAAFFile(void)
{
  char sz[cchSzMax], *pch = NULL;
  FILE *file;
  int nSav;
  flag fSav;

  if (us.fNoWrite)
    return fFalse;
  file = fopen(is.szFileOut, "w");  // Create and open the file for output.
  if (file == NULL) {
    sprintf2(S(sz), "AAF file '%s' can not be created.", is.szFileOut);
    PrintError(sz);
    return fFalse;
  }

  fprintf(file, "#: %s %s\n", szAppName, szVersionCore);

  // Output row #1.
  fprintf(file, "#A93:*,");
  if (FSzSet(ciMain.nam))
    for (pch = ciMain.nam; *pch; pch++)
      putc(*pch == ',' ? ';' : *pch, file);
  fSav = us.fEuroTime; us.fEuroTime = fTrue;
  fprintf(file, ",*,%d.%d.%d,%s,", Day, Mon, Yea, SzTim(Tim));
  us.fEuroTime = fSav;
  // pch is assigned ONLY inside this guard and the name one above it, so
  // a chart with neither a name nor a location left it at its NULL
  // initializer -- and the "if (!*pch)" below dereferenced it. That is a
  // segfault on "astrolog -q 1 1 2000 0 -oa file.aaf", which is nothing
  // more exotic than casting a chart and saving it as AAF. It hid behind
  // the default settings file, which sets both fields with -zj, so only a
  // chart that replaces them reaches it.
  //
  // An empty string rather than a guard at the test: it takes the same
  // "*" branch the no-location case already wanted, and leaves the loop
  // that follows reading a terminator instead of a wild pointer.
  pch = FSzSet(ciMain.loc) ? ciMain.loc : (char *)"";
  for (; *pch && *pch != ','; pch++)
    putc(*pch, file);
  putc(',', file);
  if (!*pch)
    putc('*', file);
  else {
    // Convert commas to other characters, since they delimit fields.
    for (pch++; *pch == ' '; pch++)
      ;
    for (; *pch && *pch != ','; pch++)
      putc(*pch, file);
    if (*pch == ',') {
      // Convert something like "Seattle, WA, USA" to "Seattle, WA (USA)".
      fprintf(file, " (");
      for (pch++; *pch == ' '; pch++)
        ;
      for (; *pch; pch++)
        putc(*pch == ',' ? ';' : *pch, file);
      putc(')', file);
    }
  }

  // Output row #2.
  nSav = us.fAnsiChar; us.fAnsiChar = 4;
  fprintf(file, "\n#B93:%f,%s,%s,", JulianDayFromTime(is.T),
    SzLocation(Lon, Lat), Zon != zonLMT && Zon != zonLAT ? SzZone(Zon) : "*");
  us.fAnsiChar = nSav;
  fprintf(file, "%c\n", Zon == zonLMT || Zon == zonLAT ? 'L' :
    (Dst != 0.0 ? '1' : '0'));

  fprintf(file, "#: AAF end\n");
  fclose(file);
  return fTrue;
}


#define FZonDst(sz) ((sz)[1] == 'D' || (sz)[1] == 'W')

// Load a Quick*Chart format file into the chart list, given a file name or a
// file handle.

flag FProcessQuickFile(CONST char *szFile, FILE *file)
{
  char szLine[cchSzMax], sz[cchSzDef];
  int i;
  flag fHaveFile, fRet = fFalse;

  if (!FOpenFileArg(szFile, &file, &fHaveFile))
    goto LDone;
  do {
    if (!FReadSzLineTrim(file, szLine, cchSzMax)) {
      fRet = fTrue;
      goto LDone;
    }

    // Parse line of 100 characters.
    CopyRgb((pbyte)szLine, (pbyte)sz, 23);
    for (i = 23-1; i >= 0 && sz[i] <= ' '; i--)
      ;
    sz[i+1] = chNull;
    ciCore.nam = SzClone(sz);
    CopyRgchToSz(szLine+23, 3, sz, cchSzDef);
    MM = NParseSz(sz, pmMon);
    DD = NParseSz(szLine+23+3, pmDay);
    CopyRgchToSz(szLine+23+7, 5, sz, cchSzDef);
    YY = NParseSz(sz, pmYea);
    CopyRgchToSz(szLine+23+12, 24-12, sz, cchSzDef);
    TT = RParseSz(sz, pmTim);
    if (FEqRgch(&szLine[23+24], "LMT", 3, fTrue))
      ZZ = zonLMT;
    else {
      CopyRgchToSz(szLine+23+24+3, 9-3, sz, cchSzDef);
      ZZ = RParseSz(sz, pmZon);
    }
    CopyRgchToSz(szLine+23+24+9, 10, sz, cchSzDef);
    OO = RParseSz(sz, pmLon);
    CopyRgchToSz(szLine+23+24+9+10, 9, sz, cchSzDef);
    AA = RParseSz(sz, pmLat);
    CopyRgb((pbyte)(szLine+23+24+9+10+9), (pbyte)sz, 25);
    for (i = 25-1; i >= 0 && sz[i] <= ' '; i--)
      ;
    sz[i+1] = chNull;
    ciCore.loc = SzClone(sz);
    SS = 0.0;
    if (FZonDst(&szLine[23+24])) {
      ZZ += 1.0; SS += 1.0;
    }
    if (!FValidCIField("Quick*Chart file"))
      goto LDone;
    if (!FAppendCIList(&ciCore))
      goto LDone;
  } while (!feof(file));

  fRet = fTrue;
LDone:
  if (!fHaveFile)
    fclose(file);
  return fRet;
}


// Write the current chart information or current chart list to an Quick*Chart
// format file, as indicated by the -oq switch.

flag FOutputQuickFile(void)
{
  char sz[cchSzMax];
  FILE *file = NULL;
  real rOff, rDst, rLon, rLat;
  int i, iMax, j, k, j2, k2, fSav1;
  flag fRet = fFalse, fSav2;
  CI *pci;

  if (us.fNoWrite)
    goto LDone;
  file = fopen(is.szFileOut, "w");  // Create and open the file for output.
  if (file == NULL) {
    sprintf2(S(sz), "Quick*Chart file '%s' can not be created.", is.szFileOut);
    PrintError(sz);
    goto LDone;
  }

  iMax = Max(is.cci, 1);
  for (i = 0; i < iMax; i++) {
    pci = iMax <= 1 ? &ciMain : &is.rgci[i];
    if (!FBetween(pci->yea, -9999, 99999)) {
      PrintWarning("Can't save this chart to Quick*Chart format because the "
        "Year field is more than 5 characters long.");
      goto LDone;
    }

    // Output line of 101 characters. SzSet() on the two user strings:
    // pci->nam and pci->loc are NULL on a chart that was never named,
    // which every other writer here already guards -- passing NULL to a
    // "%s" is undefined behaviour, and where it does not crash outright
    // it writes the literal text "(null)" into a data file another
    // program is meant to read.
    fprintf(file, "%-23.23s", SzSet(pci->nam));
    fprintf(file, "%c%c%c", szMonth[pci->mon][0],
      ChCap(szMonth[pci->mon][1]), ChCap(szMonth[pci->mon][2]));
    fSav1 = us.fAnsiChar; us.fAnsiChar = 4;
    fSav2 = us.fSeconds; us.fSeconds = fTrue;
    fprintf(file, "%3d,%5d%s", pci->day, pci->yea, SzTim(pci->tim));
    us.fAnsiChar = fSav1; us.fSeconds = fSav2;
    rDst = DstReal(pci->dst);
    rOff = GetOffsetCI(pci);
    if (pci->zon == zonLMT || pci->zon == zonLAT)
      sprintf2(S(sz), "LMT");
    else {
      sprintf2(S(sz), "   ");
      // Search for the 3 character time zone string that best matches offset.
      for (j = 0; j < cZone; j++)
        if (FSameR(rZon[j], rOff) && CchSz(szZon[j]) == 3 &&
          FZonDst(szZon[j]) == (rDst == 1.0)) {
          sprintf2(S(sz), "%s", szZon[j]);
          break;
        }
    }
    rLon = RSgn(pci->lon) * (RAbs(pci->lon) + rSmall);
    rLat = RSgn(pci->lat) * (RAbs(pci->lat) + rSmall);
    j = (int)(RFract(RAbs(rLon))*60.0);
    k = (int)(RFract(RAbs(rLat))*60.0);
    j2 = (int)(RFract(RAbs(rLon))*3600.0) % 60;
    k2 = (int)(RFract(RAbs(rLat))*3600.0) % 60;
    fprintf(file, " %s%c%02d:%02d", sz, rOff < 0.0 ? '-' : '+',
      (int)RAbs(rOff), (int)(RFract(RAbs(rOff))*60.0+rRound/60.0));
    fprintf(file, "%03d%c%02d'%02d", (int)RAbs(rLon), rLon < 0.0 ?
      'E' : 'W', j, j2);
    fprintf(file, " %02d%c%02d'%02d", (int)RAbs(rLat), rLat < 0.0 ?
      'S' : 'N', k, k2);
    fprintf(file, " %-25.25s \n", SzSet(pci->loc));
  }

  fRet = fTrue;
LDone:
  if (file != NULL)
    fclose(file);
  return fRet;
}


// Load an Astrodatabank XML format file into the chart list, given a file
// name or a file handle.

flag FProcessADBFile(CONST char *szFile, FILE *file)
{
  char szLine[cchSzLine], sz[cchSzMax], szLoc1[cchSzDef], szLoc2[cchSzDef],
    *pch, *pch2;
  int i, grf, cchSz = (us.szADB == NULL ? 0 : CchSz(us.szADB));
  flag fHaveFile, fDidOne = fFalse, fDidStart, fDidEnd, fDidLon, fRet = fFalse;

  if (!FOpenFileArg(szFile, &file, &fHaveFile))
    goto LDone;
  do {
#ifdef EXPRESS
    if (!us.fExpOff && FSzSet(us.szExpADB)) {
      for (i = us.iExpADB; i < us.iExpADB + us.cExpADB; i++)
        if (!ExpSetN(i, 0))
          goto LDone;
    }
#endif

  fDidStart = fDidEnd = fFalse;
  grf = 0;
  while (!fDidEnd) {
    if (!FReadSzLineSkip(file, szLine, cchSzLine))
      break;
    fDidLon = fFalse;
    for (pch = szLine; *pch; pch++) {
      if (FEqRgch(pch, "<adb_entry", 10, fFalse))
        fDidStart = fTrue;
      else if (!fDidStart)
        continue;
      if (FEqRgch(pch, "</adb_entry>", 12, fFalse))
        fDidEnd = fTrue;
      if ((grf & 1) == 0 && FEqRgch(pch, "imonth=\"", 8, fFalse)) {
        MM = atoi(pch + 8);
        grf |= 1;
      }
      if ((grf & 2) == 0 && FEqRgch(pch, "iday=\"", 6, fFalse)) {
        DD = atoi(pch + 6);
        grf |= 2;
      }
      if ((grf & 4) == 0 && FEqRgch(pch, "iyear=\"", 7, fFalse)) {
        YY = atoi(pch + 7);
        grf |= 4;
      }
      if ((grf & 8) == 0 && FEqRgch(pch, "sbtime_ampm=\"", 13, fFalse)) {
        pch += 13;
        for (pch2 = pch; *pch2 && *pch2 != '"'; pch2++)
          ;
        CopyRgchToSz(pch, pch2 - pch, sz, cchSzDef);
        if (*sz)
          TT = RParseSz(sz, pmTim);
        else
          TT = 12.0;  // Some records are "unknown, 12:00 used"
        grf |= 8;
      }
      if ((grf & 16) == 0 && FEqRgch(pch, "ctimetype=\"", 11, fFalse)) {
        if (pch[11] != 'l') {
          SS = pch[11] == 'd' ? 1.0 : 0.0;
          grf |= 16;
        } else {
          SS = 0.0; ZZ = zonLMT;
          grf |= (16 | 32);
        }
      }
      if ((grf & 32) == 0 && FEqRgch(pch, "stmerid=\"", 9, fFalse)) {
        pch += 9;
        for (pch2 = pch; *pch2 && *pch2 != '"'; pch2++)
          ;
        CopyRgchToSz(pch, pch2 - pch, sz, cchSzDef);
        ZZ = RParseSz(sz, pmZon);
        grf |= 32;
      }
      if ((grf & 64) == 0 && FEqRgch(pch, "slong=\"", 7, fFalse)) {
        OO = RParseSz(pch + 7, pmLon);
        grf |= 64;
        fDidLon = fTrue;
      }
      if ((grf & 128) == 0 && FEqRgch(pch, "slati=\"", 7, fFalse)) {
        AA = RParseSz(pch + 7, pmLat);
        grf |= 128;
      }
      if ((grf & 256) == 0 && FEqRgch(pch, "<sflname>", 9, fFalse)) {
        pch += 9;
        while (*pch == ' ')
          pch++;
        for (pch2 = pch; *pch2 && *pch2 != '<'; pch2++)
          ;
        CopyRgchToSz(pch, pch2 - pch, sz, cchSzDef);
        ConvertSzFromUTF8(sz);
        ciCore.nam = SzClone(sz);
        grf |= 256;
      }
      if ((grf & 512) == 0 && fDidLon && FEqRgch(pch, "\">", 2, fFalse)) {
        pch += 2;
        for (pch2 = pch; *pch2 && *pch2 != '<'; pch2++)
          ;
        CopyRgchToSz(pch, pch2 - pch, szLoc1, cchSzDef);
        grf |= 512;
      }
      if ((grf & 1024) == 0 && FEqRgch(pch, "<country", 8, fFalse)) {
        for (pch2 = pch + 8; *pch2 && *pch2 != '>'; pch2++)
          ;
        pch = pch2 + (*pch2 == '>');
        for (pch2 = pch; *pch2 && *pch2 != '<'; pch2++)
          ;
        CopyRgchToSz(pch, pch2 - pch, szLoc2, cchSzDef);
        sprintf2(S(sz), "%s, %s", szLoc1, szLoc2);
        ConvertSzFromUTF8(sz);
        ciCore.loc = SzClone(sz);
        grf |= 1024;
      }
      if (cchSz > 0 && (grf & 2048) == 0 &&
        FEqRgch(pch, us.szADB, cchSz, fFalse))
        grf |= 2048;
#ifdef EXPRESS
      if (!us.fExpOff && FSzSet(us.szExpADB)) {
        for (i = us.iExpADB; i < us.iExpADB + us.cExpADB; i++) {
          pch2 = ExpGetString(i);
          if (FSzSet(pch2) && FEqRgch(pch2, pch, CchSz(pch2), fFalse)) {
            if (!ExpSetN(i, NExpGet(i) + 1))
              goto LDone;
          }
        }
      }
#endif
    }
  }

  if ((grf & 2047) != 2047) {
    if (grf == 0 && fDidOne) {
      fRet = fTrue;
      goto LDone;
    }
    if (grf == 0)
      PrintWarning("Couldn't find any charts in Astrodatabank file.");
    else
      PrintWarning("Couldn't detect all fields in Astrodatabank file.");
    goto LDone;
  }
  ZZ += SS;
  if (!FValidCIField("Astrodatabank file"))
    goto LDone;
  if (cchSz > 0 && (grf & 2048) == 0)
    continue;
#ifdef EXPRESS
  // Skip current chart record if AstroExpression says to do so.
  if (!us.fExpOff && FSzSet(us.szExpADB)) {
    if (!NParseExpression(us.szExpADB))
      continue;
  }
#endif
  if (!FAppendCIList(&ciCore))
    goto LDone;
  fDidOne = fTrue;

  } while (!feof(file));
  fRet = fTrue;

LDone:
  if (!fHaveFile)
    fclose(file);
  return fRet;
}


// Load a Solar Fire chart export text file into the chart list, given a file
// name or a file handle.

flag FProcessSFTextFile(CONST char *szFile, FILE *file)
{
  char szLine[cchSzLine], *pch, *pch2;
  int nState = -1, cch;
  flag fHaveFile, fRet = fFalse;

  if (!FOpenFileArg(szFile, &file, &fHaveFile))
    goto LDone;
  loop {

  if (!FReadSzLineTrim(file, szLine, cchSzLine))
    break;

  if (nState <= 0) {
    if (*szLine == chNull)
      continue;
    if (nState < 0 && FMatchSz("Charts from Solar Fire", szLine))
      continue;
    if (nState < 0 && FMatchSz("Created by Esoteric Technologies", szLine)) {
      nState = 0;
      continue;
    }
    if (nState == 0)
      nState = 1;
    else
      break;
  }
  if (nState == 1) {
    for (pch = szLine; *pch; pch++)
      ;
    cch = pch - szLine;
    if (cch > 14 && FEqRgch(pch - 14, " - Natal Chart", 14, fFalse))
      pch[-14] = chNull;
    else if (cch > 13 && FEqRgch(pch - 13, " - Male Chart", 13, fFalse))
      pch[-13] = chNull;
    else if (cch > 15 && FEqRgch(pch - 15, " - Female Chart", 15, fFalse))
      pch[-15] = chNull;
    ciCore.nam = SzClone(szLine);
    nState = 2;
  } else if (nState == 2) {
    for (pch = szLine; *pch && *pch <= ' '; pch++)
      ;
    while (*pch > ' ')
      pch++;
    if (*pch == ' ')
      *pch++ = chNull;
    MM = NParseSz(szLine, pmMon);
    while (*pch && *pch <= ' ')
      pch++;
    DD = NParseSz(pch, pmDay);
    while (*pch > ' ')
      pch++;
    while (*pch && *pch <= ' ')
      pch++;
    YY = NParseSz(pch, pmYea);
    while (*pch && *pch != ',')
      pch++;
    while (*pch && (*pch == ',' || *pch == ' '))
      pch++;
    for (pch2 = pch; *pch && *pch != ','; pch++)
      ;
    if (*pch == ',')
      *pch++ = chNull;
    TT = RParseSz(pch2, pmTim);
    while (*pch && *pch == ' ')
      pch++;
    if (FBetween(*pch, 'A', 'Z')) {
      while (*pch > ' ')
        pch++;
      SS = (pch - szLine >= 3 && FZonDst(&pch[-3]) ? 1.0 : 0.0);
    } else
      SS = 0.0;
    ZZ = RParseSz(pch, pmZon) + SS;
    nState = 3;
  } else if (nState == 3) {
    for (pch2 = szLine; *pch2 && *pch2 <= ' '; pch2++)
      ;
    for (pch = pch2; *pch; pch++)
      ;
    while (pch > szLine && pch[-1] != ',')
      pch--;
    if (pch > szLine && pch[-1] == ',') {
      pch--;
      while (pch > szLine && pch[-1] != ',')
        pch--;
      if (pch > szLine && pch[-1] == ',')
        pch[-1] = chNull;
    }
    ciCore.loc = SzClone(pch2);
    AA = RParseSz(pch, pmLat);
    while (*pch && *pch != ',')
      pch++;
    while (*pch && (*pch == ',' || *pch == ' '))
      pch++;
    OO = RParseSz(pch, pmLon);
    nState = 4;
    if (!FValidCIField("text file"))
      goto LDone;
    if (!FAppendCIList(&ciCore))
      goto LDone;
  } else if (nState == 4) {
    if (*szLine == chNull)
      nState = 0;
  }

  } // loop
  if (nState < 0) {
    PrintWarning("Couldn't detect chart information in text file.");
    goto LDone;
  }

  fRet = fTrue;
LDone:
  if (!fHaveFile)
    fclose(file);
  return fRet;
}


// Load an iCalendar format file into the chart list, given a file name or a
// file handle.

flag FProcessCalendarFile(CONST char *szFile, FILE *file)
{
  char szLine[cchSzLine], *pch;
  int nState = -1, hr, min, sec;
  flag fHaveFile, fRet = fFalse;

  if (!FOpenFileArg(szFile, &file, &fHaveFile))
    goto LDone;

  loop {
    if (!FReadSzLineTrim(file, szLine, cchSzLine))
      break;

    if (nState < 0) {
      if (!FMatchSz("BEGIN:VEVENT", szLine))
        continue;
      nState = 0;
      ciCore.nam = ciCore.loc = (char *)"";
      continue;
    }
    if (FMatchSz("SUMMARY:", szLine))
      ciCore.nam = SzClone(szLine + 8);
    else if (FMatchSz("LOCATION:", szLine))
      ciCore.loc = SzClone(szLine + 9);
    else if (FMatchSz("DTSTART", szLine)) {
      for (pch = szLine + 7; *pch && *pch != ':'; pch++)
        ;
      if (CchSz(pch) < 16)
        continue;
      pch++;
      YY = (pch[0]-'0')*1000 + (pch[1]-'0')*100 + (pch[2]-'0')*10 +
        (pch[3]-'0');
      if (!FBetween(YY, 0, 9999))
        continue;
      pch += 4;
      MM = (pch[0]-'0')*10 + (pch[1]-'0');
      if (!FValidMon(MM))
        continue;
      pch += 2;
      DD = (pch[0]-'0')*10 + (pch[1]-'0');
      if (!FValidDay(DD, MM, YY))
        continue;
      pch += 3;
      hr  = (pch[0]-'0')*10 + (pch[1]-'0');
      min = (pch[2]-'0')*10 + (pch[3]-'0');
      sec = (pch[4]-'0')*10 + (pch[5]-'0');
      TT = HMS(hr, min, sec);
      if (!FValidTim(TT))
        continue;
      if (pch[6] != chNull) {
        SS = ZZ = 0;
      } else {
        SS = DstReal(ciDefa.dst); ZZ = ciDefa.zon;
      }
      nState = 1;
    } else if (FMatchSz("END:VEVENT", szLine)) {
      if (nState == 1) {
        SS = 0;
        OO = ciDefa.lon; AA = ciDefa.lat;
        if (!FAppendCIList(&ciCore))
          goto LDone;
      }
      nState = -1;
    }
  }

  fRet = fTrue;
LDone:
  if (!fHaveFile)
    fclose(file);
  return fRet;
}


// Write the current chart information or current chart list to an iCalendar
// format file, as indicated by the -oc switch.

flag FOutputCalendarFile(void)
{
  char sz[cchSzMax];
  CONST char *pch;
  FILE *file = NULL;
  int i, iMax, mon, day, yea;
  real tim;
  flag fRet = fFalse;
  CI *pci, ciT;

  if (us.fNoWrite)
    goto LDone;
  file = fopen(is.szFileOut, "w");  // Create and open the file for output.
  if (file == NULL) {
    sprintf2(S(sz), "ICalendar file '%s' can not be created.", is.szFileOut);
    PrintError(sz);
    goto LDone;
  }

  GetTimeNow(&mon, &day, &yea, &tim, 0, 0);
  fprintf(file, "BEGIN:VCALENDAR\n");
  fprintf(file, "VERSION:2.0\n");
  fprintf(file, "PRODID:astrolog.org\n");
  fprintf(file, "CALSCALE:GREGORIAN\n");

  iMax = Max(is.cci, 1);
  for (i = 0; i < iMax; i++) {
    pci = iMax <= 1 ? &ciMain : &is.rgci[i];
    if (!FBetween(pci->yea, -999, 9999)) {
      PrintWarning("Can't save this chart to iCalendar format because the "
        "Year field is more than 4 characters long.");
      goto LDone;
    }
    fprintf(file, "BEGIN:VEVENT\n");
    pch = FSzSet(pci->nam) ? pci->nam : "Astrolog chart";
    fprintf(file, "SUMMARY:%s\n", pch);
    fprintf(file, "DESCRIPTION:%s\\nhttp://www.astrolog.org/astrolog.htm\n",
      pch);
    fprintf(file, "LOCATION:%s\n",
      FSzSet(pci->loc) ? pci->loc : "Default location");
    ciT = *pci; ciT.tim += rSmall;
    AdjustTimeZone(&ciT, 0, 0);
    sprintf2(S(sz), "%04d%02d%02dT%02d%02d%02dZ",
      ciT.yea, ciT.mon, ciT.day, (int)ciT.tim, (int)(RFract(ciT.tim)*60.0),
      (int)(RFract(ciT.tim)*3600.0) % 60);
    fprintf(file, "DTSTART:%s\n", sz);
    fprintf(file, "DTEND:%s\n", sz);
    sprintf2(S(sz), "%04d%02d%02dT%02d%02d%02dZ",
      yea, mon, day, (int)tim, (int)(RFract(tim)*60.0),
      (int)(RFract(tim)*3600.0) % 60);
    fprintf(file, "DTSTAMP:%s\n", sz);
    fprintf(file, "UID:astrolog.org_%s_%d\n", sz, i);
    fprintf(file, "URL:http://www.astrolog.org/astrolog.htm\n");
    fprintf(file, "END:VEVENT\n");
  }
  fprintf(file, "END:VCALENDAR\n");

  fRet = fTrue;
LDone:
  if (file != NULL)
    fclose(file);
  return fRet;
}


// Output the chart list in memory to an Astrolog chart list file. If the
// chart list is empty, output a length zero list.

flag FOutputChartList()
{
  char sz[cchSzDef];
  FILE *file;
  CI *pci;
  int i, nSav;
  real dst;

  if (us.fNoWrite)
    return fFalse;
  file = fopen(is.szFileOut, "w");    // Create and open the file for output.
  if (file == NULL) {
    sprintf2(S(sz), "Chart list file %s can not be created.", is.szFileOut);
    PrintError(sz);
    return fFalse;
  }

  sprintf2(S(sz), "@AL%s  ; %s chart list.\n", szVerCore, szAppName); PrintF(sz);
  for (i = 0; i < is.cci; i++) {
    pci = &is.rgci[i];
    dst = DstReal(pci->dst);
    nSav = us.fAnsiChar;
    us.fAnsiChar = fFalse;
    fprintf(file, "%cqcl %.3s %2d %d %s %s ",
      chSwitchFile, szMonth[pci->mon], pci->day, pci->yea, SzTim(pci->tim),
      dst == 0.0 ? "ST" : (dst == 1.0 ? "DT" : SzZone(DstReal(dst))));
    fprintf(file, "%s %s ", SzZone(pci->zon), SzLocation(pci->lon, pci->lat));
    // Don't put double quotes within double quoted string parameters.
    putc('"', file);
    // PrintQuotedSz writes nothing for the unset name/location that chart
    // slots 3-6 start life with, the same way the chart info writer above
    // already guards. Reachable by saving a chart list that a never-named
    // chart was copied into.
    PrintQuotedSz(file, pci->nam);
    fprintf(file, "\" \"");
    PrintQuotedSz(file, pci->loc);
    fprintf(file, "\"\n");
    us.fAnsiChar = nSav;
  }
  fclose(file);
  return fTrue;
}


#ifdef SWISSGRAPH
// Output the extended star list (and asteroid list) in memory to a Daedalus
// script file, which will set Daedalus' star background to their positions.

flag FOutputDaedalusStar()
{
  char sz[cchSzDef];
  FILE *file = NULL;
  int j = 0, k;
  ES es;

  if (us.fNoWrite)
    return fFalse;
  file = fopen(is.szFileOut, "w");  // Create and open the file for output.
  if (file == NULL) {
    sprintf2(S(sz), "Daedalus file '%s' can not be created.", is.szFileOut);
    PrintError(sz);
    return fFalse;
  }
  fprintf(file, "DS\n// Created by %s %s\nIf Lt Version 3400 "
    "{Message 'This script requires Daedalus 3.4 or later to run.' Halt}\n",
    szAppName, szVersionCore);

  // Output extra stars.
  if (gs.fAllStar) {
    SwissComputeStar(0.0, NULL);
    while (SwissComputeStar(is.T, &es)) {
      k = 255 - (int)((es.mag - rStarLite) / rStarSpan * 224.0);
      k = Min(k, 255); k = Max(k, 32);
      fprintf(file, "SetStar 1 %d %d %d GrayN %d\n", j,
        (int)(Mod(270.0 - es.lon) * 32768.0 / rDegMax),
        (int)((es.lat + rDegQuad) * 32768.0 / rDegHalf), k);
      j++;
    }
  }

  // Output extra asteroids.
  if (gs.nAstLo > 0) {
    SwissComputeAsteroid(0.0, NULL, fFalse);
    while (SwissComputeAsteroid(is.T, &es, fFalse)) {
      k = 255 - (int)((es.mag - rStarLite) / rStarSpan * 224.0);
      k = Min(k, 255); k = Max(k, 32);
      fprintf(file, "SetStar 1 %d %d %d GrayN %d\n", j,
        (int)(Mod(270.0 - es.lon) * 32768.0 / rDegMax),
        (int)((es.lat + rDegQuad) * 32768.0 / rDegHalf), k);
      j++;
    }
  }

  // Output exoplanets.
  if (gs.fAllExo) {
    EnumExoplanets(NULL);
    while (EnumExoplanets(&es)) {
      EquToEcl(&es.lon, &es.lat);
      fprintf(file, "SetStar 1 %d %d %d %s\n", j,
        (int)(Mod(270.0 - es.lon) * 32768.0 / rDegMax),
        (int)((es.lat + rDegQuad) * 32768.0 / rDegHalf),
        es.ki == kGreen ? "Green" : "Maize");
      j++;
    }
  }

  fprintf(file, "nStarCount %d\nnStarSize 384\nfStars True\n", j);
  fclose(file);
  return fTrue;
}
#endif


#define PrintFSz() PrintF(sz)
#define PrintRSz(r, n) FormatR(S(sz), r, n); PrintF(sz)

// Format a real for a settings file: in szFmt when that reads back as the
// same value, so the compiled defaults keep the columns they have always
// had, and otherwise in as many digits as it takes. A lossy format is a
// lost setting: "%4.1f" wrote the 0.05 influence of aspects 19-24 as "0.1",
// and "%.0f" wrote an influence or a star's orb of 7.5 as "8".
static void FormatRExact(char *sz, int cchMax, CONST char *szFmt, real r)
{
  int n;

  sprintf2(sz, cchMax, szFmt, r);
  for (n = 6; atof(sz) != r && n <= 17; n++)
    sprintf2(sz, cchMax, "%.*g", n, r);
}

// The same, printed with a space before it: a value of 10 or more written
// through "%4.1f", having no space in front of it, ran into the one before.
static void PrintRExact(FILE *file, CONST char *szFmt, real r)
{
  char sz[cchSzDef];

  FormatRExact(S(sz), szFmt, r);
  if (sz[0] != ' ')
    PrintF(" ");
  PrintF(sz);
}

// The head of one span line, "-YR 22 33" and the like, padded to cch
// characters so the values after it keep their columns.
static void PrintSpanHead(FILE *file, CONST char *szSw, int iLo, int iHi,
  int cch)
{
  char sz[cchSzDef];

  sprintf2(S(sz), "%s %d %d", szSw, iLo, iHi);
  fprintf(file, "%-*s", cch, sz);
}

// One rulership line: "-YJ", "-YJ0", "-YJ7" or "-YJ70", an object, and one
// or two signs. The planets are written by name, as they always have been;
// any other object by number, since a three letter prefix of its name need
// not be unique, with the name in a comment.
static void PrintRulerLine(FILE *file, CONST char *szSw, int obj, int sign1,
  int sign2, flag fTwo)
{
  flag fName = FBetween(obj, 1, oPlu);

  if (fName)
    fprintf(file, "%s %.3s", szSw, szObjName[obj]);
  else
    fprintf(file, "%s %d", szSw, obj);
  // Both signs need the "0" guard: szSignName[0] is the empty string, so
  // an object with no primary ruler wrote "-YJ Ura  0" -- two arguments
  // where the switch takes three, and the file would not load back.
  // Reachable from a shipped macro: astrolog.as's own M0 41 contains
  // "-YJ Ura 0 0".
  fprintf(file, " %.3s", sign1 <= 0 ? "0" : szSignName[sign1]);
  if (fTwo)
    fprintf(file, " %.3s", sign2 <= 0 ? "0" : szSignName[sign2]);
  if (!fName)
    fprintf(file, "  ; %s", szObjName[obj]);
  fprintf(file, "\n");
}
CONST char *szDegForm = "zhdn";
CONST char *szTypSwiss[] = {"", "b", "O", "m", "j", "A"};
CONST char *szPntSwiss[] = {"", "n", "s", "p", "a"};

// Take many of the user visible settings, and write them out to a new command
// switch file, which may be read in to restore those settings. Usually this
// is used to create a new astrolog.as default settings file. This is called
// from the -od switch and the File / Save Program Settings menu command.

flag FOutputSettings()
{
  char sz[cchSzMax];
  int iep;
  FILE *file;
  int i;
  char szForce[cchSzDef];
  int nForce;
  real rForce;
  flag f1, f2, fAny;
  CONST char *szT;
  char **ppchT, *pchT, chT;
#ifdef SWISS
  int j;
#endif
#ifdef WIN
  char *pch;
#endif

  if (us.fNoWrite)
    return fFalse;
  file = fopen(is.szFileOut, "w");    // Create and open the file for output.
  if (file == NULL) {
    sprintf2(S(sz), "Settings file %s can not be created.", is.szFileOut);
    PrintError(sz);
    return fFalse;
  }

  sprintf2(S(sz), "@AD%s  ; %s %s default settings file %s\n\n",
    szVerCore, szAppName, szVersionCore, DEFAULT_INFOFILE); PrintFSz();
  PrintF(
    "; The contents of this file can be automatically generated with the\n"
    "; \"File / Save Program Settings\" menu command, or with the -od "
    "command switch.\n\n");

  {
    Borrow bSec(us.fSeconds, fTrue);
    sprintf2(S(sz), "-z %s                ", SzZone(ciDefa.zon)); PrintFSz();
  }
  PrintF("; Default time zone     [hours W or E of UTC   ]\n");
  if (ciDefa.dst != dstAuto)
    sprintf2(S(sz), "-z0 %d                   ", (int)ciDefa.dst);
  else
    sprintf2(S(sz), "-z0 Autodetect          ");
  PrintFSz();
  PrintF("; Default Daylight time [0 standard, 1 daylight]\n");
  {
    Borrow bAnsi(us.fAnsiChar, 3);
    Borrow bSec(us.fSeconds, fTrue);
    sprintf2(S(sz), "-zl %s  ", SzLocation(ciDefa.lon, ciDefa.lat)); PrintFSz();
  }
  PrintF("; Default location      [longitude and latitude]\n");
  sprintf2(S(sz), "-zv %s               ", SzElevation(us.elvDef)); PrintFSz();
  PrintF("; Default elevation     [in feet or meters     ]\n");
  sprintf2(S(sz), "-zf %s                 ", SzTemperature(us.tmpDef)); PrintFSz();
  PrintF("; Default temperature   [in Fahren. or Celsius ]\n");
  // In pieces: a name and a location are user text, and sz is cchSzMax.
  PrintF("-zj "); PrintQuotedParamSz(file, ciDefa.nam);
  PrintF(" "); PrintQuotedParamSz(file, ciDefa.loc);
  PrintF(" ; Default name and location\n\n");

  // The -Yz line needs to be before the -n line in order to take effect.
  sprintf2(S(sz), "-Yz %ld   ", us.lTimeAddition); PrintFSz();
  PrintF(
    "; Time minute addition to be used if \"now\" charts are offset.\n");
  PrintF("-n      "
    "; Comment out this line to not start with chart for \"now\".\n\n");

  sprintf2(S(sz), "%cs      ", ChDashF(us.fSidereal)); PrintFSz();
  PrintF(
    "; Which zodiac to use       [\"_s\" is tropical, \"=s\" is sidereal]\n");
  PrintF(":s ");
  FormatR(S(sz), us.rZodiacOffset, 6);
  for (i = 0; *rgZodiacOffset[i].sz; i++) {
    if (us.rZodiacOffset == rgZodiacOffset[i].r) {
      sprintf2(S(sz), "%.4s", rgZodiacOffset[i].sz);
      break;
    }
  }
  PrintFSz();
  PrintF(
    " ; Sidereal zodiac offset    [Change \"Faga\" to desired ayanamsa ]\n");
  sprintf2(S(sz), ":s%c     ", szDegForm[us.nDegForm]); PrintFSz();
  PrintF(
    "; Zodiac display format     [\"z\" is sign, \"d\" is 0-360 deg, etc]\n");
  // Before the "sr0" line and not after it: "-sr" toggles us.fEquator AND
  // us.fEquator2 (NSws, "if (ch2 != '0')"), while "-sr0" toggles only the
  // second, so the pair only round trips in this order.
  sprintf2(S(sz), "%csr     ", ChDashF(us.fEquator)); PrintFSz();
  PrintF(
    "; Equatorial longitudes     [\"=sr\" right ascension, \"_sr\" not]\n");
  sprintf2(S(sz), "%csr0    ", ChDashF(us.fEquator2)); PrintFSz();
  PrintF(
    "; Latitudes or declinations [\"_sr0\" shows lat., \"=sr0\" declin. ]\n");
  sprintf2(S(sz), "%c3      ", ChDashF(us.fDecan)); PrintFSz();
  PrintF(
    "; Decan positions           [\"=3\" is decans, \"_3\" is normal   ]\n");
  sprintf2(S(sz), "%c9      ", ChDashF(us.fNavamsa)); PrintFSz();
  PrintF(
    "; Navamsa positions         [\"=9\" is navamsa, \"_9\" is normal  ]\n");
  sprintf2(S(sz), "%cf      ", ChDashF(us.fFlip)); PrintFSz();
  PrintF(
    "; Domal chart               [\"=f\" swaps house and sign, \"_f\" not]\n");
  sprintf2(S(sz), "%cG      ", ChDashF(us.fGeodetic)); PrintFSz();
  PrintF(
    "; Geodetic houses           [\"=G\" is geodetic, \"_G\" is normal ]\n");
  sprintf2(S(sz), "%cJ      ", ChDashF(us.fIndian)); PrintFSz();
  PrintF(
    "; Indian style charts       [\"=J\" is Indian, \"_J\" is Western  ]\n");
  // "-I" takes an optional column count, and gets away with writing the
  // flag alone where the solar chart line could not: NSwI() only consumes
  // an argument when NFromSz() of it is nonzero, and the ";" that starts
  // this line's comment reads as 0. ":I" below carries the column count.
  sprintf2(S(sz), "%cI      ", ChDashF(us.fInterpret)); PrintFSz();
  PrintF(
    "; Interpretation            [\"=I\" interprets, \"_I\" doesn't    ]\n");
  sprintf2(S(sz), "%cA3     ", ChDashF(us.fAspect3D)); PrintFSz();
  PrintF(
    "; 3D aspects                [\"=A3\" uses latitude, \"_A3\" doesn't]\n");
  sprintf2(S(sz), "%cAp     ", ChDashF(us.fAspectLat)); PrintFSz();
  PrintF(
    "; 3D orbs                   [\"=Ap\" orbs span latitude too    ]\n");
  sprintf2(S(sz), "%cAP     ", ChDashF(us.fParallel2)); PrintFSz();
  PrintF(
    "; Parallels use ecliptic    [\"=AP\" ecliptic, \"_AP\" equatorial]\n");
  sprintf2(S(sz), "-RO %.3s ", us.objRequire >= 0 ? szObjName[us.objRequire] :
    "None"); PrintFSz();
  PrintF(
    "; Require object in aspects [\"None\", or an object to require   ]\n");
  i = us.nHouseSystem; sprintf2(S(sz), "-c %.4s ", i == hsEqualMC ?
    rgSystem[1].sz : (i == hsSineDelta ? rgSystem[3].sz : szSystem[i]));
  PrintFSz();
  PrintF(
    "; House system              [Change \"Plac\" to desired system   ]\n");
  sprintf2(S(sz), "%cc3     ", ChDashF(us.fHouse3D)); PrintFSz();
  PrintF(
    "; 3D house boundaries       [\"=c3\" is 3D houses, \"_c3\" is 2D   ]\n");
  // The plane as well as the flag: NSwc() sets us.nHouse3D from the
  // argument and ends in SwitchF(us.fHouse3D), which the line above
  // already carries. ":" sets the value and leaves the flag alone.
  sprintf2(S(sz), ":c3 %d   ", us.nHouse3D); PrintFSz();
  PrintF(
    "; 3D houses plane           [\"1\" prime vert., \"2\" horiz, \"3\" eq]\n");
  sprintf2(S(sz), "-h %.3s  ", szObjName[us.objCenter]); PrintFSz();
  PrintF(
    "; Central object            [Change \"Ear\" to desired center    ]\n");
  sprintf2(S(sz), "-x %.3f ", us.rHarmonic); PrintFSz();
  PrintF(
    "; Harmonic chart factor     [Change \"1\" to desired harmonic    ]\n");
  sprintf2(S(sz), "-4 %d    ", us.nDwad); PrintFSz();
  PrintF(
    "; Dwad nesting level        [Change \"1\" to desired nesting     ]\n");
  // The solar chart object, its "on Midheaven" variant and the "start of
  // sign" suffix are one switch: "-1"/"-2" with an optional "0". "_1"
  // spells none, since NSwOnAsc() zeroes both fields when fAnd is set.
  //
  // The object is written even in the none case, and has to be. NSwOnAsc()
  // parses its optional argument before it looks at fAnd, and NParseSz()
  // answers 0 for any one-character token -- its "not a number" guard sits
  // inside a "cch >= 2" test -- so a bare "_1" swallows the ";" that starts
  // this line's comment and the next word is read as a switch.
  //
  // us.fSolarWhole with no object is the one state this cannot carry: the
  // "0" suffix means "start of sign" and NSwOnAsc() forces the flag false
  // whenever fAnd zeroes the object. It is inert there anyway -- calc.cpp
  // reads it only inside "if (us.objOnAsc)".
  sprintf2(S(sz), "%c%c%s %-5.3s", us.objOnAsc == 0 ? '_' : '-',
    us.objOnAsc >= 0 ? '1' : '2', us.fSolarWhole ? "0" : "",
    szObjName[us.objOnAsc == 0 ? oSun : NAbs(us.objOnAsc)-1]);
  PrintFSz();
  PrintF(
    "; Solar chart object        [\"_1\" none, \"-1\"/\"-2\" Asc/MC, 0=sign]\n");
  sprintf2(S(sz), "%ck      ", ChDashF(us.fAnsiColor)); PrintFSz();
  PrintF(
    "; Ansi color text           [\"=k\" is color, \"_k\" is monochrome ]\n");
  sprintf2(S(sz), "%ckh     ", ChDashF(us.fTextHTML)); PrintFSz();
  PrintF(
    "; Text files in HTML        [\"=kh\" is HTML, \"_kh\" is Ansi     ]\n");
  sprintf2(S(sz), "%cb0     ", ChDashF(us.fSeconds)); PrintFSz();
  PrintF(
    "; Print zodiac seconds      [\"_b0\" to minute, \"=b0\" to second  ]\n");
  sprintf2(S(sz), "%cb1     ", ChDashF(us.fSecond1K)); PrintFSz();
  PrintF(
    "; Print zodiac milliseconds [\"_b1\" to second, \"=b1\" to millisec]\n");
  sprintf2(S(sz), "%cb2     ", ChDashF(us.fSecondHide)); PrintFSz();
  PrintF(
    "; Don't display :00 seconds [\"_b2\" shows anyway, \"=b2\" skips   ]\n");
  // The -bU Matrix-stars flag is the one legacy -b spelling still
  // written: it is a preference beside the selection, not part of it.
  // The selection itself has a section of its own, below.
  sprintf2(S(sz), "%cbU     ", ChDashF(us.fMatrixStar)); PrintFSz();
  PrintF(
    "; Matrix fixed stars only   [\"=bU\" uses them, \"_bU\" doesn't   ]\n");
  sprintf2(S(sz), "%cv0     ", ChDashF(us.fVelocity)); PrintFSz();
  PrintF(
    "; Show average velocities   [\"=v0\" average, \"_v0\" does absolute]\n");
  sprintf2(S(sz), "=v3 %d   ", us.fListDecan ? us.nDecanType : 0); PrintFSz();
  PrintF(
    "; Wheel subdivision type    [Change \"0\" to desired subdivision ]\n");
  // nAspectSort is an index, not the switch letter that set it, so map
  // it back through the same order the -a handler reads.
  // ":a", not "-a". CHART TYPE IS NOT A SAVED SETTING, and "-a" would
  // change it: NSwa() opens with SwitchF(us.fAspList), NSwm() with
  // SwitchF(us.fMidpoint). The ":" prefix sets neither -- FSwitchF()
  // returns the flag unchanged when none of fOr, fAnd and fNot is set --
  // while the sort letter still lands.
  sprintf2(S(sz), ":a%c     ", "jonOPACDM"[us.nAspectSort]); PrintFSz();
  PrintF(
    "; Aspect list sort order    [j power, o orb, n orb value, O name]\n");
  // "-Yma", not "-ma": the flag without the chart. ":" cannot help here,
  // because this one IS a boolean and ":" would leave it unchanged.
  sprintf2(S(sz), "%cYma    ", ChDashF(us.fMidAspect)); PrintFSz();
  PrintF(
    "; Aspects to midpoints too  [\"=Yma\" shows them, \"_Yma\" doesn't]\n");
  sprintf2(S(sz), ":w %d    ", us.nWheelRows); PrintFSz();
  PrintF(
    "; Wheel chart text rows     [Change \"0\" to desired wheel rows  ]\n");
  sprintf2(S(sz), ":gs %d   ", us.nAppSep); PrintFSz();
  PrintF("; Aspect orb type           "
    "[\"0\" +/-, \"1\" app/sep, \"2\" wax/wan ]\n");
  sprintf2(S(sz), ":d %d   ", us.nDivision); PrintFSz();
  PrintF(
    "; Searching divisions       [Change \"48\" to desired divisions  ]\n");
  // The ":" prefix on the five below is load-bearing. Each of these
  // switches sets a value AND toggles a chart type flag -- NSwN ends in
  // SwitchF(us.fAtlasLook), NSwP in SwitchF(us.fArabic), NSwL in
  // SwitchF(us.fAstroGraph), NSwXL in SwitchF(gs.fLabelCity) -- and
  // chart type is not a saved setting. ":" sets neither: FSwitchF()
  // returns the flag unchanged when none of fOr, fAnd and fNot is set,
  // while the value still lands.
  sprintf2(S(sz), ":L %d %d ", us.nAstroGraphStep, us.nAstroGraphDist);
  PrintFSz();
  PrintF(
    "; Astro-Graph step, distance[Degrees between lines, and around  ]\n");
  sprintf2(S(sz), ":P%c %d  ", us.nArabicSort <= 0 ? 'i' :
    (char)us.nArabicSort, us.nArabicParts); PrintFSz();
  PrintF(
    "; Arabic parts, sort order  [\"i\" index, \"z\" zodiac, \"n\" name  ]\n");
  sprintf2(S(sz), ":U%c     ", us.nStarSort <= 0 ? 'i' :
    (char)us.nStarSort); PrintFSz();
  PrintF(
    "; Star sort order           [\"i\" index, \"z\" zodiac, \"n\" name  ]\n");
  sprintf2(S(sz), ":N %d   ", us.nAtlasList); PrintFSz();
  PrintF(
    "; Atlas rows to list        [Change to desired number of cities ]\n");
  sprintf2(S(sz), "-Yb %d   ", us.nBioday); PrintFSz();
  PrintF(
    "; Biorhythm day cycle       [Change \"1\" to desired day length   ]\n");
  // The decan type as well as the flag: the "=v3" line above carries the
  // type only while the decan listing is on, and ":" here sets the type
  // without touching us.fListDecan either way.
  sprintf2(S(sz), ":v3 %d   ", Max(us.nDecanType, 1)); PrintFSz();
  PrintF(
    "; Decan display type        [\"1\" ruler, \"2\" sign, \"3\" nakshatra]\n");
  // ":E0" leaves us.fEphemeris alone; the argument is a rate letter and a
  // factor, the two halves NSwE() reads out of one token.
  sprintf2(S(sz), ":E0 %c%d  ", us.nEphemRate == -2 ? 'n' :
    (us.nEphemRate == -1 ? 'h' : (us.nEphemRate == 1 ? 'm' :
    (us.nEphemRate == 2 ? 'y' : 'd'))), us.nEphemFactor); PrintFSz();
  PrintF(
    "; Ephemeris step            [\"n\" min, \"h\" hour, \"d\" day, etc ]\n");
  sprintf2(S(sz), "%c5      ", ChDashF(us.fListAuto)); PrintFSz();
  PrintF(
    "; Transits go to chart list [\"=5\" sets list, \"_5\" does nothing ]\n");
  sprintf2(S(sz), ":I %d   ", us.nScreenWidth); PrintFSz();
  PrintF(
    "; Text screen columns       [Change \"80\" to desired columns    ]\n");
  sprintf2(S(sz), "%cI0     ", ChDashF(us.fSabian)); PrintFSz();
  PrintF(
    "; Interpret Sabian symbols  [\"=I0\" for Sabian, \"_I0\" for normal]\n");
  sprintf2(S(sz), "-YQ %d   ", us.nScrollRow); PrintFSz();
  PrintF(
    "; Text screen scroll limit  [Change \"24\" or set to \"0\" for none]\n");
  // ":Ys" carries the offset without toggling us.fSidereal2, which the
  // "%cYs" line below already carries.
  sprintf2(S(sz), ":Ys %.5f ", us.rZodiacOffsetAll); PrintFSz();
  PrintF(
    "; Solar system plane offset [Degrees added to every position    ]\n");
  sprintf2(S(sz), "%cYs     ", ChDashF(us.fSidereal2)); PrintFSz();
  PrintF(
    "; Use plane of solar system [\"_Ys\" is ecliptic, \"=Ys\" is solar ]\n");
  sprintf2(S(sz), "%cYh     ", ChDashF(us.fBarycenter)); PrintFSz();
  PrintF(
    "; Barycenter instead of Sun [\"=Yh\" is barycentric, \"_Yh\" not ]\n");
  sprintf2(S(sz), "%cYf     ", ChDashF(us.fRefract)); PrintFSz();
  PrintF(
    "; Atmospheric refraction    [\"=Yf\" applies it, \"_Yf\" doesn't ]\n");
  sprintf2(S(sz), "%cYc     ", ChDashF(us.fHouseAngle)); PrintFSz();
  PrintF(
    "; Cusps are house positions [\"=Yc\" positions, \"_Yc\" angles   ]\n");
  sprintf2(S(sz), "%cYn0    ", ChDashF(us.fNoNutation)); PrintFSz();
  PrintF(
    "; Tropical zodiac nutation  [\"_Yn0\" nutates, \"=Yn0\" doesn't  ]\n");
  sprintf2(S(sz), "%cYT     ", ChDashF(us.fTruePos)); PrintFSz();
  PrintF(
    "; True space positions      [\"=YT\" is true, \"_YT\" apparent   ]\n");
  sprintf2(S(sz), "%cYV     ", ChDashF(us.fTopoPos)); PrintFSz();
  PrintF(
    "; Topocentric positions     [\"=YV\" topocentric, \"_YV\" geo    ]\n");
  sprintf2(S(sz), "%cYo     ", ChDashF(us.fWriteOld)); PrintFSz();
  PrintF(
    "; Old style chart info files[\"=Yo\" is old style, \"_Yo\" is new]\n");
  sprintf2(S(sz), "%cYnn    ", ChDashF(us.fNaturalNode)); PrintFSz();
  PrintF(
    "; Natural node distances    [\"=Ynn\" is natural, \"_Ynn\" not   ]\n");
  sprintf2(S(sz), "%cYp     ", ChDashF(us.fPolarAsc)); PrintFSz();
  PrintF(
    "; Polar Ascendant           [\"=Yp\" flips it, \"_Yp\" doesn't   ]\n");
  sprintf2(S(sz), "%cYRh    ", ChDashF(us.fIgnoreAuto)); PrintFSz();
  PrintF(
    "; Auto restrict unavailable [\"=YRh\" hides them, \"_YRh\" not   ]\n");
  // "-YUb0" sets both of these and "-YUb" only the first, so the pair
  // round trips in this order and no other.
  sprintf2(S(sz), "%cYUb0   ", ChDashF(us.fStarMagAbs)); PrintFSz();
  PrintF(
    "; Star magnitude absolute   [\"=YUb0\" absolute, \"_YUb0\" not   ]\n");
  sprintf2(S(sz), "%cYUb    ", ChDashF(us.fStarMagDist)); PrintFSz();
  PrintF(
    "; Star magnitude by distance[\"=YUb\" adjusts it, \"_YUb\" not  ]\n");
  sprintf2(S(sz), "%c~0     ", ChDashF(us.fExpOff)); PrintFSz();
  PrintF(
    "; AstroExpressions off      [\"=~0\" ignores them, \"_~0\" runs  ]\n");
  sprintf2(S(sz), "%cYm     ", ChDashF(us.fMoonMove)); PrintFSz();
  PrintF(
    "; Moons orbit central obj   [\"=Ym\" orbits it, \"_Ym\" doesn't   ]\n");
  sprintf2(S(sz), "%cYn     ", ChDashF(us.fTrueNode)); PrintFSz();
  PrintF(
    "; Which Nodes and Lilith    [\"_Yn\" shows mean, \"=Yn\" shows true]\n");
  sprintf2(S(sz), "%cYu%c    ", ChDashF(us.fEclipse), us.fEclipseAny ? '0' : ' ');
  PrintFSz();
  PrintF(
    "; Show eclipse information  [\"=Yu0\" shows, \"_Yu0\" doesn't show ]\n");
  sprintf2(S(sz), "%cYd     ", ChDashF(us.fEuroDate)); PrintFSz();
  PrintF(
    "; European date format      [\"_Yd\" is M/D/Y, \"=Yd\" is D-M-Y    ]\n");
  sprintf2(S(sz), "%cYt     ", ChDashF(us.fEuroTime)); PrintFSz();
  PrintF(
    "; European time format      [\"_Yt\" is AM/PM, \"=Yt\" is 24 hour  ]\n");
  sprintf2(S(sz), "%cYv     ", ChDashF(us.fEuroDist)); PrintFSz();
  PrintF(
    "; European length units     [\"_Yv\" is imperial, \"=Yv\" is metric]\n");
  sprintf2(S(sz), "%cYr     ", ChDashF(us.fRound)); PrintFSz();
  PrintF(
    "; Show rounded positions    [\"=Yr\" rounds, \"_Yr\" doesn't       ]\n");
  sprintf2(S(sz), "%cYC     ", ChDashF(us.fSmartCusp)); PrintFSz();
  PrintF(
    "; Smart cusp displays       [\"=YC\" is smart, \"_YC\" is normal   ]\n");
  sprintf2(S(sz), "%cYO     ", ChDashF(us.fSmartSave)); PrintFSz();
  PrintF(
    "; Smart copy and printing   [\"=YO\" does it smart, \"_YO\" doesn't]\n");
  sprintf2(S(sz), "%cY8     ", ChDashF(us.fClip80)); PrintFSz();
  PrintF(
    "; Clip text to end of line  [\"=Y8\" clips, \"_Y8\" doesn't clip   ]\n");
  sprintf2(S(sz), "-Ya%d    ", us.nCharset); PrintFSz();
  PrintF(
    "; Input character encoding  [0-3 is Default, IBM, Latin-1, UTF8]\n");
  sprintf2(S(sz), "%cYz1    ", ChDashF(us.fOffsetOnly)); PrintFSz();
  PrintF(
    "; Combine DST and time zone [\"=Yz1\" combines, \"_Yz1\" doesn't   ]\n");
  sprintf2(S(sz), ":Yao%d   ", us.nCharsetOut); PrintFSz();
  PrintF(
    "; Output character set      [\"0\" ASCII, \"1\" IBM, \"2\" MS, \"3\" ]\n");
  // rInvalid means "work Delta-T out", which is what "_Yz0" alone asks
  // for; any other value is the number of seconds to force.
  if (us.rDeltaT == rInvalid)
    sprintf2(S(sz), "_Yz0    ");
  else
    sprintf2(S(sz), "-Yz0 %.4f ", us.rDeltaT);
  PrintFSz();
  PrintF(
    "; Delta-T seconds           [\"_Yz0\" computes it, or force one ]\n");
  sprintf2(S(sz), "-YzO %.4f ", us.rObjAddition); PrintFSz();
  PrintF(
    "; Object position addition  [Degrees added to every object     ]\n");
  sprintf2(S(sz), "-YzC %.4f ", us.rCuspAddition); PrintFSz();
  PrintF(
    "; Cusp position addition    [Degrees added to every house cusp ]\n");
  // The "0" suffix is us.fObjRotWhole, the way "-10" carries
  // us.fSolarWhole with the solar chart object.
  sprintf2(S(sz), "-Y1%s %.3s %.3s ", us.fObjRotWhole ? "0" : "",
    szObjName[us.objRot1], szObjName[us.objRot2]); PrintFSz();
  PrintF(
    "; Rotate objects            [\"0\" uses the start of the sign   ]\n");
  sprintf2(S(sz), "-YZ %d   ", us.nHorizon); PrintFSz();
  PrintF(
    "; Rising chart gradient     [\"0\" through \"7\"                 ]\n");
  // The sixteen chart sub-option flags in one field, because every one of
  // them is otherwise spelt as a sub-letter of a CHART TYPE switch and the
  // prefix that carries the preference also selects the chart. See
  // rgpfSubopt[] in switch.cpp for what each bit is; the order there is
  // this line's format.
  sprintf2(S(sz), "-Y2 #%04x ", NSuboptFlags()); PrintFSz();
  PrintF(
    "; Chart sub-option flags    [Packed; see -Y2 in the -H help text ]\n");
  sprintf2(S(sz), "-YRd %d  ", us.nSignDiv); PrintFSz();
  PrintF(
    "; Sign divisions            [Change \"3\" to desired divisions  ]\n");
  sprintf2(S(sz), "-Y5I %d %d ", us.iExpADB, us.cExpADB); PrintFSz();
  PrintF(
    "; Astrodatabank filter      [Starting index, and how many      ]\n");
  sprintf2(S(sz), "-YP %d   ", us.nArabicNight); PrintFSz();
  PrintF(
    "; Arabic part formula       [\"1\" is fixed, \"0\" checks if night ]\n");

  PrintF("\n-Yw "); FormatR(S(sz), us.rStation, 5); PrintFSz();
  PrintF("       ; Stationary movement threshold  [0.0 is never \"S\"]\n");
  sprintf2(S(sz),
    ":pd %9.5f ; Real days per progressed day   [365 is secondary]\n",
    us.rProgDay); PrintFSz();
  PrintF(":pC "); FormatR(S(sz), us.rProgCusp, 5); PrintFSz();
  PrintF("       ; Progressed cusp movement ratio [1.0 is quotidian]\n");
  sprintf2(S(sz), ":pO %3.3s", us.objProgArc >= 0 ? szObjName[us.objProgArc] :
    "Non"); PrintFSz();
  PrintF("       ; Solar arc based on this planet [-1 is fixed rate]\n");
  sprintf2(S(sz), "%cpc", ChDashF(us.fProgRAMC)); PrintFSz();
  PrintF("           ; Solar arc recalc based on MC   [=pc recalculates]\n");
  sprintf2(S(sz), ":pa %d", us.nProgArc); PrintFSz();
  PrintF("         ; Direction arc and measure      [1,3 RA; 2,3 Naibod]\n");
  sprintf2(S(sz), "%cpv", ChDashF(us.fProgConverse)); PrintFSz();
  PrintF("           ; Converse progress/directions   [=pv is converse]\n");

  // The ephemeris (EPHEMERIS_PLUGINS_PLAN.md 5.3), in a section of its
  // own and as the dialog that sets it shows it: the one picked, then
  // each file, server or token set for any source, beside that row's own
  // label, in the dialog's order. It sat among the display flags, with
  // its two comments on lines of their own and the parameters between
  // them (2026-10-25, the maintainer: "gets shoved in a weird place").
  // No order dependence: these are the only lines the selection has, and
  // nothing reads them until a cast. -bE is written even at its default,
  // so a round trip always carries it; a parameter only when set, since
  // "" or NULL -- the default -- writes nothing, which is why the sweep's
  // poison-to-empty reads back as still default rather than lost.
  {
    flag rgfDone[cEphParam];
    int rgiepRow[cEphParam + 1], cRow, isrc, k;

    PrintF("\n\n; EPHEMERIS (Setting / Ephemeris Settings):\n\n");
    PrintF("-bE "); PrintQuotedParamSz(file, SzSet(us.szEphemSource));
    PrintF(" ; Ephemeris [");
    for (isrc = 0; isrc < CEphSrc(); isrc++) {
      sprintf2(S(sz), "%s%s", isrc > 0 ? " " : "", PephsrcGet(isrc)->szKey);
      PrintFSz();
    }
    PrintF("]\n");
    for (iep = 0; iep < cEphParam; iep++)
      rgfDone[iep] = fFalse;
    for (isrc = 0; isrc <= CEphSrc(); isrc++) {
      if (isrc < CEphSrc())
        cRow = CEphDialogRowsOf(PephsrcGet(isrc)->szKey, rgiepRow,
          cEphParam + 1);
      else {
        // Last, any parameter no source in this build shows: one a
        // settings file carried in for a source compiled out, which is
        // written back rather than dropped.
        for (cRow = 0; cRow < cEphParam; cRow++)
          rgiepRow[cRow] = cRow;
      }
      for (k = 0; k < cRow; k++) {
        iep = rgiepRow[k];
        if (iep < 0 || iep >= cEphParam || rgfDone[iep] ||
          FEphParamDefaulted(iep))
          continue;
        rgfDone[iep] = fTrue;
        sprintf2(S(sz), "-bP %s.%s ", rgephparam[iep].szSrc,
          rgephparam[iep].ep.szKey);
        PrintFSz();
        PrintQuotedParamSz(file, us.rgszEphParam[iep]);
        sprintf2(S(sz), " ; %s\n", rgephparam[iep].ep.szLabel);
        PrintFSz();
      }
    }
  }

  PrintF("\n\n; FILE PATHS (-Yi1 through -Yi9):\n; For example, "
    "point -Yi1 to ephemeris dir, -Yi2 to font dir, etc.\n\n");
  for (i = 0; i < 10; i++)
    if (FSzSet(us.rgszPath[i])) {
      sprintf2(S(sz), "-Yi%d ", i); PrintFSz();
      PrintQuotedParamSz(file, us.rgszPath[i]);
      PrintF("\n");
    }

  // Printed in pieces, never through sprintf2(): sz is cchSzMax and these
  // hold whatever the user put in them. A star list or an AstroExpression
  // runs to hundreds of characters, and a truncated one does not merely
  // lose its tail -- it loses the closing quote, and the next word becomes
  // a switch. That is what the "-M0" macro writer below has always done.
  PrintF("-Y5i "); PrintQuotedParamSz(file, us.szADB); PrintF("\n");
  PrintF("-YkE "); PrintQuotedParamSz(file, us.szAstColor); PrintF("\n");
  PrintF("-YkU "); PrintQuotedParamSz(file, us.szStarsColor); PrintF("\n");
  PrintF("-YUx "); PrintQuotedParamSz(file, us.szExoList); PrintF("\n");
  // The "0" suffix is us.fStarsList: both spellings take the file name,
  // and which one is written is the flag.
  PrintF(us.fStarsList ? "-YRU0 " : "-YRU ");
  PrintQuotedParamSz(file, us.szStarsList); PrintF("\n");
  PrintF("; Astrodatabank, asteroid color, star color, exoplanet and "
    "star list files\n");

#ifdef EXPRESS
  // Every AstroExpression hook, driven from the registry's own table
  // rather than a second copy of it, so a hook added there is written
  // here without anyone remembering to. A user who keeps expressions in
  // astrolog.as used to lose all of them the first time they saved.
  //
  // Quoted with whichever of ' and " the expression itself does not
  // contain. NParseCommandLine() honours both; an expression holding both
  // cannot be written, which no built-in macro does and this says out
  // loud rather than corrupting.
  PrintF("\n\n; ASTROEXPRESSION HOOKS:\n\n");
  fAny = fFalse;
  for (i = 0; FSwitchTildeRow(i, &szT, &ppchT); i++)
    if (FSzSet(*ppchT)) {
      f1 = f2 = fFalse;
      for (pchT = *ppchT; *pchT; pchT++) {
        f1 |= (*pchT == '"');
        f2 |= (*pchT == '\'');
      }
      if (f1 && f2) {
        sprintf2(S(sz), "; [-%s holds both quote characters and cannot "
          "be written]\n", szT);
        PrintFSz();
        continue;
      }
      chT = f1 ? '\'' : '"';
      sprintf2(S(sz), "-%s %c", szT, chT); PrintFSz();
      PrintF(*ppchT);
      sprintf2(S(sz), "%c\n", chT); PrintFSz();
      fAny = fTrue;
    }
  if (!fAny)
    PrintF("; [No AstroExpressions defined]\n");
#endif

  PrintF("\n\n; DEFAULT RESTRICTIONS:\n"
    ";  0-10: Ear Sun Moo Mer Ven Mar Jup Sat Ura Nep Plu\n"
    "; 11-21: Chi Cer Pal Jun Ves Nor Sou Lil For Ver EP\n"
    "; 22-33: Asc 2nd 3rd Nad 5th 6th Des 8th 9th MC 11th 12th\n"
    "; 34-42: Vul Cup Had Zeu Kro Apo Adm Vulk Pos\n"
    "; 43-51: Hyg Pho Eri Hau Mak Gon Qua Sed Orc\n"
    "; 52-78: Planetary moons\n"
    "; 79-83: Planetary centers of body\n"
    "; 84-133: Fixed stars\n"
    "\n");
  PrintSpanHead(file, "-YR", 0, oMain, 13);
  for (i = 0; i <= oMain; i++) PrintF(SzNumF(ignore[i]));
  PrintF("   ; Planets\n");
  PrintSpanHead(file, "-YR", oMain+1, oCore, 13);
  for (i = oMain+1; i <= oCore; i++) PrintF(SzNumF(ignore[i]));
  PrintF("   ; Minor planets\n");
  PrintSpanHead(file, "-YR", cuspLo, cuspHi, 13);
  for (i = cuspLo; i <= cuspHi; i++) PrintF(SzNumF(ignore[i]));
  PrintF(" ; House cusps\n");
  PrintSpanHead(file, "-YR", uranLo, uranHi, 13);
  for (i = uranLo; i <= uranHi; i++) PrintF(SzNumF(ignore[i]));
  PrintF("       ; Uranians\n");
  PrintSpanHead(file, "-YR", dwarfLo, dwarfHi, 13);
  for (i = dwarfLo; i <= dwarfHi; i++) PrintF(SzNumF(ignore[i]));
  PrintF("       ; Dwarfs\n");
  PrintSpanHead(file, "-YR", moonsLo, moonsHi, 13);
  for (i = moonsLo; i <= moonsHi; i++) PrintF(SzNumF(ignore[i]));
  PrintF(" ; Moons\n");
  PrintSpanHead(file, "-YR", cobLo, cobHi, 13);
  for (i = cobLo; i <= cobHi; i++) PrintF(SzNumF(ignore[i]));
  PrintF("               ; Centers of body\n");
  PrintSpanHead(file, "-YR", starLo, starLo+cStar/2-1, 13);
  for (i = starLo; i <= starLo+cStar/2-1; i++) PrintF(SzNumF(ignore[i]));
  PrintF(" ; Fixed stars\n");
  PrintSpanHead(file, "-YR", starLo+cStar/2, starHi, 13);
  for (i = starLo+cStar/2; i <= starHi; i++) PrintF(SzNumF(ignore[i]));
  PrintF(" ; Fixed stars\n\n");

  PrintF("; DEFAULT TRANSIT RESTRICTIONS:\n\n");
  PrintSpanHead(file, "-YRT", 0, oMain, 13);
  for (i = 0; i <= oMain; i++) PrintF(SzNumF(ignore2[i]));
  PrintF("   ; Planets\n");
  PrintSpanHead(file, "-YRT", oMain+1, oCore, 13);
  for (i = oMain+1; i <= oCore; i++) PrintF(SzNumF(ignore2[i]));
  PrintF("   ; Minor planets\n");
  PrintSpanHead(file, "-YRT", cuspLo, cuspHi, 13);
  for (i = cuspLo; i <= cuspHi; i++) PrintF(SzNumF(ignore2[i]));
  PrintF(" ; House cusps\n");
  PrintSpanHead(file, "-YRT", uranLo, uranHi, 13);
  for (i = uranLo; i <= uranHi; i++) PrintF(SzNumF(ignore2[i]));
  PrintF("       ; Uranians\n");
  PrintSpanHead(file, "-YRT", dwarfLo, dwarfHi, 13);
  for (i = dwarfLo; i <= dwarfHi; i++) PrintF(SzNumF(ignore2[i]));
  PrintF("       ; Dwarfs\n");
  PrintSpanHead(file, "-YRT", moonsLo, moonsHi, 13);
  for (i = moonsLo; i <= moonsHi; i++) PrintF(SzNumF(ignore2[i]));
  PrintF(" ; Moons\n");
  PrintSpanHead(file, "-YRT", cobLo, cobHi, 13);
  for (i = cobLo; i <= cobHi; i++) PrintF(SzNumF(ignore2[i]));
  PrintF("               ; Centers of Body\n");
  PrintSpanHead(file, "-YRT", starLo, starLo+cStar/2-1, 13);
  for (i = starLo; i <= starLo+cStar/2-1; i++) PrintF(SzNumF(ignore2[i]));
  PrintF(" ; Fixed stars\n");
  PrintSpanHead(file, "-YRT", starLo+cStar/2, starHi, 13);
  for (i = starLo+cStar/2; i <= starHi; i++) PrintF(SzNumF(ignore2[i]));
  PrintF(" ; Fixed stars\n\n");

  sprintf2(S(sz), "-YR0 %s%s ; Restrict sign changes, direction changes\n",
    SzNumF(us.fIgnoreSign), SzNumF(us.fIgnoreDir)); PrintFSz();
  sprintf2(S(sz), "-YR1 %s%s ; "
    "Restrict latitude direction changes, distance direction changes\n",
    SzNumF(us.fIgnoreDiralt), SzNumF(us.fIgnoreDirlen)); PrintFSz();
  sprintf2(S(sz), "-YR2 %s%s ; "
    "Restrict latitude zero node crossings, distance equivalence\n\n",
    SzNumF(us.fIgnoreAlt0), SzNumF(us.fIgnoreDisequ)); PrintFSz();
  PrintF("-YR7 ");
  for (i = 0; i < rrMax; i++) PrintF(SzNumF(ignore7[i]));
  PrintF(
    " ; Restrict rulerships: std, esoteric, hierarch, exalt, Ray\n-YRZ ");
  for (i = 0; i < arDir; i++) PrintF(SzNumF(ignorez[i]));
  PrintF("   ; Restrict angle events: rising, zenith, setting, nadir\n-YRp ");
  PrintF(SzNumF(ignorez[arVer])); PrintF(SzNumF(ignorez[arAnt]));
  PrintF("       ; Restrict prime vertical: vertex, antivertex\n");
  // Which individual aspects are restricted. "-A <count>" above carries
  // only the contiguous case, because us.nAsp is DERIVED from this array
  // -- AdjustAspectCount() walks down from cAspect to the first
  // unrestricted aspect -- so an aspect switched off in the Aspect
  // Restrictions dialog with a later one left on was lost entirely.
  // "-RA1" allows them all, and the numbers after it switch off the ones
  // that were off. The trailing ";" ends the list of its own accord:
  // NParseSz(";", pmAspect) is 0, and the loop stops on a zero.
  PrintF("-RA1");
  for (i = 1; i <= cAspect; i++)
    if (ignorea[ASPT(i)]) {
      sprintf2(S(sz), " %d", i); PrintFSz();
    }
  PrintF(" ; Restricted aspects, by number\n");
  // And the count after them, not before: every "-RA" ends in
  // AdjustAspectCount(), which recomputes us.nAsp from the array, so a
  // "-A" line earlier in the file would be undone by the line above. The
  // two agree whenever the Aspect Settings dialog set them, since it
  // keeps them in step; when they disagree the explicit count wins, which
  // is what it did before this line existed.
  sprintf2(S(sz), "-A %d", us.nAsp); PrintFSz();
  PrintF(" ; Number of aspects [Change \"5\" to desired number]\n\n\n");

  PrintF("; DEFAULT ASPECT ORBS:\n"
    ";  1- 5: Con Opp Squ Tri Sex\n"
    ";  6-11: Inc SSx SSq Ses Qui BQn\n"
    "; 12-18: SQn Sep Nov BNv BSp TSp QNv\n"
    "; 19-24: TDc Un1 Un2 Un3 Un4 Un5\n\n-YAo 1 5    ");
  for (i = 1; i <= 5; i++) { PrintF(" "); PrintRSz(rAspOrb[ASPT(i)], -6); }
  PrintF("      ; Major aspects\n-YAo 6 11   ");
  for (i = 6; i <= 11; i++) { PrintF(" "); PrintRSz(rAspOrb[ASPT(i)], -6); }
  PrintF("    ; Minor aspects\n-YAo 12 18  ");
  for (i = 12; i <= 18; i++) { PrintF(" "); PrintRSz(rAspOrb[ASPT(i)], -6); }
  PrintF("  ; Obscure aspects\n-YAo 19 24  ");
  for (i = 19; i <= 24; i++) { PrintF(" "); PrintRSz(rAspOrb[ASPT(i)], -6); }
  PrintF("  ; Very obscure aspects\n\n");

  // An aspect whose angle has been changed from the standard one.
  // Only the changed ones are written, the way the object
  // customization section only writes what differs from its default.
  PrintF("; CHANGED ASPECT ANGLES:\n\n");
  fAny = fFalse;
  for (i = 1; i <= cAspect; i++) {
    if (rAspAngle[ASPT(i)] == rAspAngleDef[ASPT(i)])
      continue;
    fAny = fTrue;
    sprintf2(S(sz), "-Aa %d ", i); PrintFSz();
    PrintRSz(rAspAngle[ASPT(i)], -6);
    sprintf2(S(sz), "  ; %s\n", szAspectName[i]); PrintFSz();
  }
  if (!fAny)
    PrintF("; [No aspect angles are different from defaults]\n");
  PrintF("\n\n");

  // An aspect's display name, abbreviation or glyph description, "-YAD".
  // Only the changed ones; an unchanged part is written as "", which the
  // switch reads as "keep the default".
  PrintF("; CHANGED ASPECT NAMES:\n\n");
  fAny = fFalse;
  for (i = 1; i <= cAspect2; i++) {
    flag fName = !FEqSz(szAspectDisp[i], szAspectName[i]),
      fAbbrev = !FEqSz(szAspectAbbrevDisp[i], szAspectAbbrev[i]),
      fGlyph = !FEqSz(szAspectGlyphDisp[i], szAspectGlyph[i]);
    if (!fName && !fAbbrev && !fGlyph)
      continue;
    fAny = fTrue;
    sprintf2(S(sz), "-YAD %d ", i); PrintFSz();
    PrintQuotedParamSz(file, fName ? szAspectDisp[i] : ""); PrintF(" ");
    PrintQuotedParamSz(file, fAbbrev ? szAspectAbbrevDisp[i] : "");
    PrintF(" ");
    PrintQuotedParamSz(file, fGlyph ? szAspectGlyphDisp[i] : "");
    PrintF("\n");
  }
  if (!fAny)
    PrintF("; [No aspect names are different from defaults]\n");
  PrintF("\n\n");

  PrintF("; DEFAULT MAX PLANET ASPECT ORBS:\n\n");
  PrintSpanHead(file, "-YAm", 0, oMain, 12);
  for (i = 0; i <= oMain; i++) { PrintF(" "); PrintRSz(rgobjset[i].orb, -306); }
  PrintF("      ; Planets\n");
  PrintSpanHead(file, "-YAm", oMain+1, oCore, 12);
  for (i = oMain+1; i <= oCore; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].orb, -306); }
  PrintF("      ; Minor planets\n");
  PrintSpanHead(file, "-YAm", cuspLo, cuspHi, 12);
  for (i = cuspLo; i <= cuspHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].orb, -306); }
  PrintF("  ; Cusp objects\n");
  PrintSpanHead(file, "-YAm", uranLo, uranHi, 12);
  for (i = uranLo; i <= uranHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].orb, -306); }
  PrintF("              ; Uranians\n");
  PrintSpanHead(file, "-YAm", dwarfLo, dwarfHi, 12);
  for (i = dwarfLo; i <= dwarfHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].orb, -306); }
  PrintF("              ; Dwarfs\n");
  PrintSpanHead(file, "-YAm", moonsLo, cobHi, 12);
  for (i = moonsLo; i <= cobHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].orb, -306); }
  PrintF("  ; Moons and body centers\n");
  PrintSpanHead(file, "-YAm", starLo, starLo, 12);
  FormatRExact(S(sz), "%4.0f", rgobjset[starLo].orb); PrintFSz();
  PrintF("                                              ; Fixed stars\n");

  PrintF("\n; DEFAULT PLANET ASPECT ORB ADDITIONS:\n\n");
  PrintSpanHead(file, "-YAd", 0, oMain, 12);
  for (i = 0; i <= oMain; i++) { PrintF(" "); PrintRSz(rgobjset[i].add, -6); }
  PrintF("    ; Planets\n");
  PrintSpanHead(file, "-YAd", oMain+1, oCore, 12);
  for (i = oMain+1; i <= oCore; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].add, -6); }
  PrintF("    ; Minor planets\n");
  PrintSpanHead(file, "-YAd", cuspLo, cuspHi, 12);
  for (i = cuspLo; i <= cuspHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].add, -6); }
  PrintF("  ; Cusp objects\n");
  PrintSpanHead(file, "-YAd", uranLo, uranHi, 12);
  for (i = uranLo; i <= uranHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].add, -6); }
  PrintF("        ; Uranians\n");
  PrintSpanHead(file, "-YAd", dwarfLo, dwarfHi, 12);
  for (i = dwarfLo; i <= dwarfHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].add, -6); }
  PrintF("        ; Dwarfs\n");
  PrintSpanHead(file, "-YAd", moonsLo, cobHi, 12);
  for (i = moonsLo; i <= cobHi; i++)
    { PrintF(" "); PrintRSz(rgobjset[i].add, -6); }
  PrintF("  ; Moons and body centers\n");
  PrintSpanHead(file, "-YAd", starLo, starLo, 12);
  FormatRExact(S(sz), " %.0f", rgobjset[starLo].add); PrintFSz();
  PrintF("                        ; Fixed stars\n\n\n");

  PrintF("; DEFAULT INFLUENCES:\n\n");
  PrintSpanHead(file, "-Yj", 0, oMain, 11);
  for (i = 0; i <= oMain; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].inf); }
  PrintF("     ; Planets\n");
  PrintSpanHead(file, "-Yj", oMain+1, oCore, 11);
  for (i = oMain+1; i <= oCore; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].inf); }
  PrintF("     ; Minor planets\n");
  PrintSpanHead(file, "-Yj", cuspLo, cuspHi, 11);
  for (i = cuspLo; i <= cuspHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].inf); }
  PrintF("  ; Cusp objects\n");
  PrintSpanHead(file, "-Yj", uranLo, uranHi, 11);
  for (i = uranLo; i <= uranHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].inf); }
  PrintF("           ; Uranians\n");
  PrintSpanHead(file, "-Yj", dwarfLo, dwarfHi, 11);
  for (i = dwarfLo; i <= dwarfHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].inf); }
  PrintF("           ; Dwarfs\n");
  PrintSpanHead(file, "-Yj", moonsLo, cobHi, 11);
  for (i = moonsLo; i <= cobHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].inf); }
  PrintF("  ; Moons and body centers\n");
  PrintSpanHead(file, "-Yj", starLo, starLo, 12);
  FormatRExact(S(sz), "%2.0f", rgobjset[starLo].inf); PrintFSz();
  PrintF("                                   ; Fixed stars\n\n");

  PrintF("-YjC 1 12  ");
  for (i = 1; i <= cSign; i++)
    { PrintRExact(file, " %.0f", rHouseInf[i]); }
  PrintF("  ; Houses\n\n-YjA 1 5   ");

  // Every aspect the Aspect Settings dialog and "-YjA" reach, 1 to
  // cAspect. The writer stopped at 18, so the influence of the six very
  // obscure aspects was lost on every save.
  for (i = 1; i <= 5; i++)
    PrintRExact(file, "%4.1f", rAspInf[ASPT(i)]);
  PrintF("          ; Major aspects\n-YjA 6 11  ");
  for (i = 6; i <= 11; i++)
    PrintRExact(file, "%4.1f", rAspInf[ASPT(i)]);
  PrintF("      ; Minor aspects\n-YjA 12 18 ");
  for (i = 12; i <= 18; i++)
    PrintRExact(file, "%4.1f", rAspInf[ASPT(i)]);
  PrintF("  ; Obscure aspects\n");
  PrintSpanHead(file, "-YjA", 19, cAspect, 11);
  for (i = 19; i <= cAspect; i++)
    PrintRExact(file, "%4.1f", rAspInf[ASPT(i)]);
  PrintF("  ; Very obscure aspects\n\n");

  PrintF("; DEFAULT TRANSIT INFLUENCES:\n\n");
  PrintSpanHead(file, "-YjT", 0, oMain, 11);
  for (i = 0; i <= oMain; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].tinf); }
  PrintF("  ; Planets\n");
  PrintSpanHead(file, "-YjT", oMain+1, oCore, 11);
  for (i = oMain+1; i <= oCore; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].tinf); }
  PrintF("  ; Minor planets\n");
  PrintSpanHead(file, "-YjT", cuspLo, cuspHi, 11);
  for (i = cuspLo; i <= cuspHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].tinf); }
  PrintF("  ; Cusp objects\n");
  PrintSpanHead(file, "-YjT", uranLo, uranHi, 11);
  for (i = uranLo; i <= uranHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].tinf); }
  PrintF("        ; Uranians\n");
  PrintSpanHead(file, "-YjT", dwarfLo, dwarfHi, 11);
  for (i = dwarfLo; i <= dwarfHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].tinf); }
  PrintF("        ; Dwarfs\n");
  PrintSpanHead(file, "-YjT", moonsLo, cobHi, 11);
  for (i = moonsLo; i <= cobHi; i++)
    { PrintRExact(file, " %2.0f", rgobjset[i].tinf); }
  PrintF("  ; Moons and body centers\n");
  PrintSpanHead(file, "-YjT", starLo, starLo, 12);
  FormatRExact(S(sz), "%2.0f", rgobjset[starLo].tinf); PrintFSz();
  PrintF("                                ; Fixed stars\n\n");

  PrintF("-Yj0");
  PrintRExact(file, " %.0f", rgrBonusInf[1]);
  PrintRExact(file, " %.0f", rgrBonusInf[2]);
  PrintRExact(file, " %.0f", rHouseInf[cSign + 1]);
  PrintRExact(file, " %.0f", rHouseInf[cSign + 2]);
  PrintF(" ");
  PrintF(" ; In ruling sign, exalted sign, ruling house, exalted house\n");
  PrintF("-Yj7");
  for (i = 3; i <= 5; i++)
    PrintRExact(file, " %.0f", rgrBonusInf[i]);
  for (i = cSign + 3; i <= cSign + 5; i++)
    PrintRExact(file, " %.0f", rHouseInf[i]);
  PrintF(" ");
  PrintF(" ; In Esoteric, Hierarchical, Ray ruling (signs, houses)\n\n\n");

  PrintF("; DEFAULT RULERSHIPS & EXALTATIONS:\n\n");
  // The planets always, and any other object the switches accept (0 to
  // oNorm) where it differs from the compiled default. Only the planets
  // were ever written, so "-YJ Chi Ari Tau" changed Chiron's ruler for the
  // session and lost it on the next save; "-YJ7" and "-YJ70" were not
  // written at all.
  for (i = 0; i <= oNorm; i++)
    if (FBetween(i, 1, oPlu) || ruler1[OBJT(i)] != ruler1Def[OBJT(i)] ||
      ruler2[OBJT(i)] != ruler2Def[OBJT(i)])
      PrintRulerLine(file, "-YJ", i, ruler1[OBJT(i)], ruler2[OBJT(i)], fTrue);
  PrintF("\n");
  for (i = 0; i <= oNorm; i++)
    if (FBetween(i, 1, oPlu) || exalt[OBJT(i)] != exaltDef[OBJT(i)])
      PrintRulerLine(file, "-YJ0", i, exalt[OBJT(i)], 0, fFalse);
  fAny = fFalse;
  for (i = 0; i <= oNorm; i++)
    if (rgObjEso1[OBJT(i)] != rgObjEso1Def[OBJT(i)] ||
      rgObjEso2[OBJT(i)] != rgObjEso2Def[OBJT(i)]) {
      if (!fAny)
        PrintF("\n");
      fAny = fTrue;
      PrintRulerLine(file, "-YJ7", i, rgObjEso1[OBJT(i)], rgObjEso2[OBJT(i)],
        fTrue);
    }
  fAny = fFalse;
  for (i = 0; i <= oNorm; i++)
    if (rgObjHie1[OBJT(i)] != rgObjHie1Def[OBJT(i)] ||
      rgObjHie2[OBJT(i)] != rgObjHie2Def[OBJT(i)]) {
      if (!fAny)
        PrintF("\n");
      fAny = fTrue;
      PrintRulerLine(file, "-YJ70", i, rgObjHie1[OBJT(i)],
        rgObjHie2[OBJT(i)], fTrue);
    }
  PrintF("\n\n");

  PrintF("; DEFAULT RAYS:\n\n-Y7C 1 12  ");
  for (i = 1; i <= cSign; i++)
    { sprintf2(S(sz), " %d", rgSignRay[SIGT(i)]); PrintFSz(); }
  PrintF("  ; Signs\n");
  // The whole span "-Y7O" accepts, 0 to oNorm. The minor planets, the
  // cusps (whose defaults are not zero), the moons and the body centers
  // were skipped, so a Ray set on any of them was lost on save.
  {
    static CONST struct { int iLo, iHi; CONST char *szPad, *szName; } rgspan[] =
      {{0, oMain, "             ", "Planets"},
      {oMain+1, oCore, "             ", "Minor planets"},
      {cuspLo, cuspHi, "           ", "Cusp objects"},
      {uranLo, uranHi, "                 ", "Uranians"},
      {dwarfLo, dwarfHi, "                 ", "Dwarfs"},
      {moonsLo, oNorm, "  ", "Moons and body centers"}};
    int k;

    for (k = 0; k < (int)(sizeof(rgspan)/sizeof(rgspan[0])); k++) {
      PrintSpanHead(file, "-Y7O", rgspan[k].iLo, rgspan[k].iHi, 11);
      for (i = rgspan[k].iLo; i <= rgspan[k].iHi; i++)
        { sprintf2(S(sz), " %d", rgObjRay[OBJT(i)]); PrintFSz(); }
      sprintf2(S(sz), "%s; %s\n", rgspan[k].szPad, rgspan[k].szName);
      PrintFSz();
    }
  }
  PrintF("\n\n");

  PrintF("; DEFAULT COLORS:\n; Black, White, Gray, LtGray, "
    "Red, Maize, Yellow, Green, Cyan, Blue, Purple,\n"
    "; Magenta, Maroon, DkGreen, DkCyan, DkBlue; "
    "Element, Ray, Star, Planet;\n"
    "; DkGray, Orange, Pink, Brown, Indigo, Forest, Amber, Rose, Sky, Violet"
    "\n\n");
  PrintSpanHead(file, "-YkO", 0, oMain, 11);
  for (i = 0; i <= oMain; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("      ; Planet colors\n");
  PrintSpanHead(file, "-YkO", oMain+1, oCore, 11);
  for (i = oMain+1; i <= oCore; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("      ; Minor colors\n");
  PrintSpanHead(file, "-YkO", cuspLo, cuspHi, 11);
  for (i = cuspLo; i <= cuspHi; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("  ; Cusp colors\n");
  PrintSpanHead(file, "-YkO", uranLo, uranHi, 11);
  for (i = uranLo; i <= uranHi; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("              ; Uranian colors\n");
  PrintSpanHead(file, "-YkO", dwarfLo, dwarfHi, 11);
  for (i = dwarfLo; i <= dwarfHi; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("              ; Dwarf colors\n");
  PrintSpanHead(file, "-YkO", moonsLo, moonsLo+11, 11);
  for (i = moonsLo; i <= moonsLo+11; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("  ; Moons\n");
  PrintSpanHead(file, "-YkO", moonsLo+12, moonsLo+23, 11);
  for (i = moonsLo+12; i <= moonsLo+23; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("  ; Moons\n");
  PrintSpanHead(file, "-YkO", moonsLo+24, cobHi, 11);
  for (i = moonsLo+24; i <= cobHi; i++)
    { sprintf2(S(sz), " %s", SzColor2(rgobjset[i].kolor)); PrintFSz(); }
  PrintF("                  ; Moons\n");
  PrintSpanHead(file, "-YkO", starLo, starLo, 11);
  sprintf2(S(sz), " %s", SzColor2(rgobjset[starLo].kolor)); PrintFSz();
  for (i = 0; i < 46; i++) PrintF(" ");
  PrintF("; Fixed stars\n\n-YkA 1 5   ");

  for (i = 1; i <= 5; i++)
    { sprintf2(S(sz), " %s", SzColor2(kAspA[ASPT(i)])); PrintFSz(); }
  PrintF("          ; Major aspect colors\n-YkA 6 11  ");
  for (i = 6; i <= 11; i++)
    { sprintf2(S(sz), " %s", SzColor2(kAspA[ASPT(i)])); PrintFSz(); }
  PrintF("      ; Minor aspect colors\n-YkA 12 18 ");
  for (i = 12; i <= 18; i++)
    { sprintf2(S(sz), " %s", SzColor2(kAspA[ASPT(i)])); PrintFSz(); }
  PrintF("  ; Obscure aspect colors\n-YkA 19 24 ");
  for (i = 19; i <= cAspect; i++)
    { sprintf2(S(sz), " %s", SzColor2(kAspA[ASPT(i)])); PrintFSz(); }
  PrintF("      ; Extra aspect colors\n\n-YkC       ");

  for (i = eFir; i <= eWat; i++)
    { sprintf2(S(sz), " %s", SzColor2(kElemA[i])); PrintFSz(); }
  PrintF("                      ; Element colors\n-Yk7 1 7   ");
  for (i = 1; i <= cRay; i++)
    { sprintf2(S(sz), " %s", SzColor2(kRayA[RAYT(i)])); PrintFSz(); }
  PrintF("          ; Ray colors\n-Yk0 1 7   ");
  for (i = 1; i <= cRainbow; i++)
    { sprintf2(S(sz), " %s", SzColor2(kRainbowA[i])); PrintFSz(); }
  PrintF("          ; Rainbow colors\n-Yk  0 8   ");
  for (i = 0; i <= 8; i++)
    { sprintf2(S(sz), " %s", SzColor2(kMainA[i])); PrintFSz(); }
  PrintF("  ; Main colors\n\n\n");

#ifdef SWISS
  PrintF("; OBJECT CUSTOMIZATION:\n\n");
  fAny = fFalse;
  // Standard objects can be renamed with -YD too. Before this loop the
  // save covered custom slots and stars only, so a renamed planet or
  // cusp kept its name for the session and lost it on the next save.
  for (i = 0; i < custLo; i++) {
    if (FObjDispCustom(i)) {
      fAny = fTrue;
      sprintf2(S(sz), "-YD %d ", i); PrintFSz();
      PrintQuotedParamSz(file, szObjDisp[i]); PrintF("\n");
    }
  }
  for (i = custLo; i <= custHi; i++) {
    j = i - custLo;
    f1 = (rgObjSwiss[j] != rgObjSwissDef[j] || rgTypSwiss[j] !=
      rgTypSwissDef[j] || rgPntSwiss[j] != 0 || rgFlgSwiss[j] != 0);
    // A name that was not found is not one to save: -Ye looks it up again.
    f2 = FObjDispCustom(i) && !FObjDispUnknown(szObjDisp[i]);
    if (!f1 && !f2)
      continue;
    fAny = fTrue;
    if (f1) {
      sprintf2(S(sz), "-Ye%s%s%s%s%s%s%s%s %d %d%s",
        szTypSwiss[rgTypSwiss[j]], szPntSwiss[rgPntSwiss[j]],
        (rgFlgSwiss[j] & 1) ? "H" : "", (rgFlgSwiss[j] & 2) ? "S" : "",
        (rgFlgSwiss[j] & 4) ? "B" : "", (rgFlgSwiss[j] & 8) ? "N" : "",
        (rgFlgSwiss[j] & 16) ? "T" : "", (rgFlgSwiss[j] & 32) ? "V" : "",
        i, rgObjSwiss[j], f2 ? " " : "\n"); PrintFSz();
    }
    if (f2) {
      sprintf2(S(sz), "-YD %d ", i); PrintFSz();
      PrintQuotedParamSz(file, szObjDisp[i]); PrintF("\n");
    }
  }
  if (!fAny)
    PrintF("; [No objects are different from defaults]\n");
  PrintF("\n\n; STAR CUSTOMIZATION:\n\n");
  fAny = fFalse;
  for (i = starLo; i <= starHi; i++) {
    j = i - starLo + 1;
    f1 = FSzSet(szStarCustom[j]);
    f2 = FObjDispCustom(i);
    if (!f1 && !f2)
      continue;
    fAny = fTrue;
    if (f1) {
      sprintf2(S(sz), "-YU %d ", i); PrintFSz();
      PrintQuotedParamSz(file, szStarCustom[j]);
      sprintf2(S(sz), "%s", f2 ? " " : "\n");
      PrintFSz();
    }
    if (f2) {
      sprintf2(S(sz), "-YD %d ", i); PrintFSz();
      PrintQuotedParamSz(file, szObjDisp[i]); PrintF("\n");
    }
  }
  if (!fAny)
    PrintF("; [No star objects are different from defaults]\n");
  PrintF("\n\n");
#endif

  // An object's diameter ("-YS") and, for the bodies the Matrix formulas
  // compute, its orbital elements ("-YE"). Only those that differ from the
  // compiled defaults, which InitProgram() keeps.
  PrintF("; CHANGED OBJECT DIAMETERS AND ORBITS:\n\n");
  fAny = fFalse;
  for (i = 0; i <= oNorm; i++) {
    if (rObjDiam[i] == rObjDiamDef[i])
      continue;
    fAny = fTrue;
    sprintf2(S(sz), "-YS %d", i); PrintFSz();
    PrintRExact(file, "%.10g", rObjDiam[i]);
    sprintf2(S(sz), "  ; %s\n", szObjName[i]); PrintFSz();
  }
#ifdef MATRIX
  for (i = 0; i <= oNorm; i++) {
    CONST OE *poe;
    int k, cr = (int)(sizeof(OE)/sizeof(real));

    // Earth and the Sun share a row, which Earth writes.
    if (!FObjOE(i) || (i > 0 && IoeFromObj(i) == IoeFromObj(i-1)))
      continue;
    poe = &rgoe[IoeFromObj(i)];
    for (k = 0; k < cr; k++)
      if (((CONST real *)poe)[k] !=
        ((CONST real *)&rgoeDef[IoeFromObj(i)])[k])
        break;
    if (k >= cr)
      continue;
    fAny = fTrue;
    // In the switch's argument order, which is not the structure's.
    sprintf2(S(sz), "-YE %d", i); PrintFSz();
    PrintRExact(file, "%.10g", poe->sma);
    PrintRExact(file, "%.10g", poe->ec0); PrintRExact(file, "%.10g", poe->ec1);
    PrintRExact(file, "%.10g", poe->ec2);
    PrintRExact(file, "%.10g", poe->in0); PrintRExact(file, "%.10g", poe->in1);
    PrintRExact(file, "%.10g", poe->in2);
    PrintRExact(file, "%.10g", poe->ap0); PrintRExact(file, "%.10g", poe->ap1);
    PrintRExact(file, "%.10g", poe->ap2);
    PrintRExact(file, "%.10g", poe->an0); PrintRExact(file, "%.10g", poe->an1);
    PrintRExact(file, "%.10g", poe->an2);
    PrintRExact(file, "%.10g", poe->ma0); PrintRExact(file, "%.10g", poe->ma1);
    PrintRExact(file, "%.10g", poe->ma2);
    sprintf2(S(sz), "  ; %s\n", szObjName[i]); PrintFSz();
  }
#endif
  if (!fAny)
    PrintF("; [No object diameters or orbits are different from defaults]\n");
  PrintF("\n\n");

#ifdef INTERPRET
  // The interpretation phrases, "-YI" and its five siblings. Only those
  // that differ from the compiled text.
  PrintF("; CHANGED INTERPRETATION TEXT:\n\n");
  fAny = fFalse;
  {
    static CONST struct {
      CONST char *szSw, **rgsz, **rgszDef;
      int iLo, iHi;
    } rgyi[] = {{"-YI",   szMindPart,  szMindPartDef,  0, cObj},
      {"-YIa",  szDesc,      szDescDef,      1, cSign},
      {"-YIv",  szDesire,    szDesireDef,    1, cSign},
      {"-YIC",  szLifeArea,  szLifeAreaDef,  1, cSign},
      {"-YIA",  szInteract,  szInteractDef,  1, cAspect},
      {"-YIA0", szTherefore, szThereforeDef, 1, cAspect}};
    int k;

    for (k = 0; k < (int)(sizeof(rgyi)/sizeof(rgyi[0])); k++)
      for (i = rgyi[k].iLo; i <= rgyi[k].iHi; i++) {
        if (FEqSz(SzSet(rgyi[k].rgsz[i]), SzSet(rgyi[k].rgszDef[i])))
          continue;
        fAny = fTrue;
        sprintf2(S(sz), "%s %d ", rgyi[k].szSw, i); PrintFSz();
        PrintQuotedParamSz(file, rgyi[k].rgsz[i]); PrintF("\n");
      }
  }
  if (!fAny)
    PrintF("; [No interpretation text is different from defaults]\n");
  PrintF("\n\n");
#endif

  // Forced object positions, i.e. the "-F" and "-Fm" switches. Note this
  // walks every object rather than any one dialog's range: a forced
  // position may be set on anything from 0 to cObj, and dropping the ones
  // outside some narrower range would silently discard the user's setting.
  PrintF("; FORCED OBJECT POSITIONS:\n\n");
  fAny = fFalse;
  for (i = 0; i <= cObj; i++) {
    if (FForceNone(force[i]))
      continue;
    fAny = fTrue;
    if (FForcePos(force[i])) {
      // Forced to a zodiac position. The parse is ZD(sign, deg) plus a
      // rDegMax bias, so take the bias off and split it back up. The sign
      // is written abbreviated, which FMatchSz() reads back on a three
      // character prefix, and the degrees through FormatR() so an exact
      // value survives instead of being rounded to whole degrees.
      rForce = RForcePos(force[i]);
      nForce = SFromZ(rForce);
      FormatR(S(szForce), rForce - ZFromS(nForce), -6);
      sprintf2(S(sz), "-F %d %.3s %s\n", i, szSignName[nForce], szForce);
      PrintFSz();
    } else {
      // Forced to a midpoint of two objects, packed as a single negative
      // number by the -Fm parse; unpack it the way CastChart() does.
      sprintf2(S(sz), "-Fm %d %d %d\n", i,
        ObjForceMid1(force[i]), ObjForceMid2(force[i]));
      PrintFSz();
    }
  }
  if (!fAny)
    PrintF("; [No objects are forced to a position]\n");
  PrintF("\n\n");

#ifdef GRAPH
  PrintF("; GRAPHICS DEFAULTS:\n\n");
  sprintf2(S(sz), "%cXJ              ", ChDashF(gs.fIndianWheel)); PrintFSz();
  PrintF("; Indian type wheels [\"_XJ\" is Western, \"=XJ\" is Indian  ]\n");
  sprintf2(S(sz), "%cXm              ", ChDashF(gs.fColor)); PrintFSz();
  PrintF("; Color charts       [\"=Xm\" is color, \"_Xm\" is monochrome]\n");
  sprintf2(S(sz), "%cXr              ", ChDashF(gs.fInverse)); PrintFSz();
  PrintF("; Reverse background [\"_Xr\" is black, \"=Xr\" is white     ]\n");
  // Written verbatim, and read back verbatim. Upstream subtracted the
  // sidebar width here and NSwXw() added it back, which only agrees when
  // fSidebar reads the same at both ends -- and it cannot, because that
  // macro tests gi.nMode and the chart mode is not a saved setting. Saving
  // a wheel chart with its sidebar showing narrowed the window by half a
  // SIDESIZE every time, with nothing to put it back.
  sprintf2(S(sz), ":Xw %d %d      ", gs.xWin, gs.yWin); PrintFSz();
  PrintF("; Default X and Y resolution\n");
  sprintf2(S(sz), ":Xs %d          ", gs.nScale); PrintFSz();
  PrintF("; Character scale     [100-400]\n");
  sprintf2(S(sz), ":XS %d          ", gs.nScaleText); PrintFSz();
  PrintF("; Graphics text scale [100-400]\n");
  sprintf2(S(sz), ":XI0 %d %d        ", (int)gs.rBackPct, gs.nBackOrient);
  PrintFSz();
  PrintF("; Transparency % and background orientation [0-100, -1 to 1 ]\n");
  sprintf2(S(sz), "%cXQ              ", ChDashF(gs.fKeepSquare)); PrintFSz();
  PrintF(
    "; Square charts [\"=XQ\" forces square, \"_XQ\" allows rectangle]\n");
  sprintf2(S(sz), "%cXQ0             ", ChDashF(gs.fAutoScale)); PrintFSz();
  PrintF(
    "; Autoscale     [\"=XQ0\" autoscales glyphs, \"_XQ0\" doesn't   ]\n");
  sprintf2(S(sz), "%cXu              ", ChDashF(gs.fBorder)); PrintFSz();
  PrintF(
    "; Chart border  [\"=Xu\" shows border, \"_Xu\" doesn't show     ]\n");
  sprintf2(S(sz), "%cXx              ", ChDashF(gs.fThick)); PrintFSz();
  PrintF(
    "; Thicker lines [\"=Xx\" is thicker, \"_Xx\" is thinner         ]\n");
  sprintf2(S(sz), "%cXx0             ", ChDashF(gs.fAntialias)); PrintFSz();
  PrintF(
    "; Antialiasing  [\"=Xx0\" is antialiased lines, \"_Xx0\" is not ]\n");
  sprintf2(S(sz), "%cXA              ", ChDashF(gs.fLabelAsp)); PrintFSz();
  PrintF(
    "; Glyphed lines [\"=XA\" glyphs on aspect lines, \"_XA\" doesn't]\n");
  sprintf2(S(sz), "%cXL              ", ChDashF(gs.fLabelCity)); PrintFSz();
  PrintF(
    "; Show cities   [\"=XL\" shows them in charts, \"_XL\" doesn't  ]\n");
  sprintf2(S(sz), "%cXv0             ", ChDashF(gs.fDoSidebar)); PrintFSz();
  PrintF(
    "; Show sidebar  [\"=Xv0\" shows on right edge, \"_Xv0\" doesn't ]\n");
  sprintf2(S(sz), ":Xv %d            ", gs.nDecaFill); PrintFSz();
  PrintF(
    "; Wheel fill    [\"0\" none, \"1\" standard, \"2\" rainbow, etc.  ]\n");
  // The colouring choice as well as the flag: NSwXL sets gs.nLabelCity
  // from the sub-letter, and the "%cXL" line above carries only
  // gs.fLabelCity. ":" again, so this line does not toggle that flag.
  sprintf2(S(sz), ":XL%d            ", gs.nLabelCity); PrintFSz();
  PrintF(
    "; Atlas city coloring       [\"1\" through \"5\", when -XA is on   ]\n");
  // ":Xp"/":Xp0" only records whether a PostScript file would be complete
  // or encapsulated; NSwXp() leaves gs.ft alone under this prefix.
  sprintf2(S(sz), ":Xp%-13s", gs.fPSComplete ? "0" : ""); PrintFSz();
  PrintF(
    "; PostScript     [\":Xp0\" complete, \":Xp\" encapsulated     ]\n");
  sprintf2(S(sz), "%cXt              ", ChDashF(gs.fText)); PrintFSz();
  PrintF(
    "; Chart info     [\"=Xt\" prints it on the chart, \"_Xt\" not ]\n");
  sprintf2(S(sz), "%cXi              ", ChDashF(gs.fAlt)); PrintFSz();
  PrintF(
    "; Alternate mode [\"=Xi\" is the alternate chart, \"_Xi\" not ]\n");
  sprintf2(S(sz), "%cXl              ", ChDashF(gs.fLabel)); PrintFSz();
  PrintF(
    "; Object labels  [\"=Xl\" labels them, \"_Xl\" doesn't        ]\n");
  sprintf2(S(sz), "%cXj              ", ChDashF(gs.fJetTrail)); PrintFSz();
  PrintF(
    "; Jet trails     [\"=Xj\" keeps old frames, \"_Xj\" clears    ]\n");
  sprintf2(S(sz), "%cXe              ", ChDashF(gs.fEquator)); PrintFSz();
  PrintF(
    "; Equator line   [\"=Xe\" draws it on maps, \"_Xe\" doesn't   ]\n");
  sprintf2(S(sz), "%cXC              ", ChDashF(gs.fHouseExtra)); PrintFSz();
  PrintF(
    "; House rings    [\"=XC\" draws the extra ones, \"_XC\" not   ]\n");
  sprintf2(S(sz), "%cXU              ", ChDashF(gs.fAllStar)); PrintFSz();
  PrintF(
    "; All stars      [\"=XU\" draws sefstars.txt, \"_XU\" doesn't ]\n");
  sprintf2(S(sz), "%cXUx             ", ChDashF(gs.fAllExo)); PrintFSz();
  PrintF(
    "; All exoplanets [\"=XUx\" draws them, \"_XUx\" doesn't      ]\n");
  sprintf2(S(sz), "%cYXe             ", ChDashF(gs.fEcliptic)); PrintFSz();
  PrintF(
    "; Ecliptic line  [\"=YXe\" draws it on maps, \"_YXe\" doesn't ]\n");
  // "-YXk0" sets both of these and "-YXk" only the first, so the pair
  // round trips in this order and no other, like the -YUb family.
  sprintf2(S(sz), "%cYXk0            ", ChDashF(gs.fColorHouse)); PrintFSz();
  PrintF(
    "; House coloring [\"=YXk0\" colors houses, \"_YXk0\" doesn't  ]\n");
  sprintf2(S(sz), "%cYXk             ", ChDashF(gs.fColorSign)); PrintFSz();
  PrintF(
    "; Sign coloring  [\"=YXk\" colors signs, \"_YXk\" doesn't     ]\n");
  sprintf2(S(sz), "%cYXK0            ", ChDashF(gs.fAltPalette)); PrintFSz();
  PrintF(
    "; Palette        [\"=YXK0\" is the alternate one, \"_YXK0\" not]\n");
  sprintf2(S(sz), ":XE%d %d %d       ", gs.nAstLabel, gs.nAstLo, gs.nAstHi);
  PrintFSz();
  PrintF(
    "; Asteroid range [Label style, then the low and high numbers  ]\n");
  sprintf2(S(sz), ":YXj0 %d          ", gs.zspace); PrintFSz();
  PrintF(
    "; Orbit trail Z  [Depth of the solar system orbit trails      ]\n");
  sprintf2(S(sz), ":YXW %d           ", gs.nTriangles); PrintFSz();
  PrintF(
    "; Triangle count [Subdivisions in the wireframe globe         ]\n");
  PrintF("-YXt "); PrintQuotedParamSz(file, gs.szSidebar); PrintF("\n");
  PrintF("; Extra sidebar text\n");
  // Both halves of -YXU in one call, which is what the un-suffixed
  // spelling does: it replaces the two lists rather than appending. The
  // constellation set alone is thousands of characters, which is why this
  // is printed rather than formatted.
  PrintF("-YXU "); PrintQuotedParamSz(file, gs.szStarsLin);
  PrintF(" "); PrintQuotedParamSz(file, gs.szStarsLnk); PrintF("\n");
  PrintF("; Star names to link up, and the indexes of the pairs\n");
  sprintf2(S(sz), "%cXN              ", ChDashF(gs.fAnimMap)); PrintFSz();
  PrintF(
    "; Animate map    [\"=XN\" rotates the map, \"_XN\" the time  ]\n");
  sprintf2(S(sz), "%cX8              ", ChDashF(gs.fMoonWheel)); PrintFSz();
  PrintF(
    "; Moons in wheels[\"=X8\" orbits the planet, \"_X8\" doesn't  ]\n");
  // NSwXU() ends in SwitchF(gs.fAllStar), which is a chart type toggle
  // and not a saved setting, so ":" again -- the two bits land and the
  // toggle is left where it was.
  sprintf2(S(sz), ":XU%d             ", gs.nAllStar); PrintFSz();
  PrintF(
    "; Star dot, name [\"0\" neither, \"1\" dot, \"2\" name, \"3\" both]\n");
  // "_X1" spells none: NSwX1Or2() zeroes gs.objLeft when fAnd is set and
  // takes no argument in that case.
  if (gs.objLeft == 0)
    sprintf2(S(sz), "_X1              ");
  else
    sprintf2(S(sz), ":X%c %.3s          ", gs.objLeft > 0 ? '1' : '2',
      szObjName[NAbs(gs.objLeft)-1]);
  PrintFSz();
  PrintF(
    "; Rotate wheel   [\"_X1\" none, \"-X1\" left edge, \"-X2\" top   ]\n");
  sprintf2(S(sz), ":Xk %s          ", SzColor2(gi.kiPen)); PrintFSz();
  PrintF(
    "; Pen scribble color\n");
  sprintf2(S(sz), ":Xkv %s         ", SzColor2(gs.kiDeca)); PrintFSz();
  PrintF(
    "; Wheel corners decoration color\n");
  // "w" and "b" are the same gs.chBmpMode with gi.fBmp telling them apart;
  // every other spelling is the mode's own letter. Reading gi.fBmp first
  // collapsed them all: it is true by default, so "Xbp" -- the PNG box in
  // File Settings -- and the four text modes all came back as Windows .bmp.
  sprintf2(S(sz), ":Xb%c             ", gs.chBmpMode == 'B' ?
    (gi.fBmp ? 'w' : 'b') : ChUncap(gs.chBmpMode));
  PrintFSz();
  PrintF(
    "; Bitmap file type   [\"Xbw\" is Windows .bmp, \"Xbp\" is .png  ]\n");
  sprintf2(S(sz), ":YXG %06d      ", nGlyphAll); PrintFSz();
  PrintF("; Glyphs for [Capricorn, Uranus, Pluto, Lilith, Vertex, Eris]\n");
  sprintf2(S(sz), ":YXg %d           ", gs.nGridCell); PrintFSz();
  PrintF("; Aspect grid cells  [\"0\" for autodetect  ]\n");
  sprintf2(S(sz), ":YXS %.1f         ", gs.rspace); PrintFSz();
  PrintF("; Orbit radius in AU [\"0.0\" for autodetect]\n");
  sprintf2(S(sz), ":YXj %d           ", gs.cspace); PrintFSz();
  PrintF("; Orbit trail count\n");
  sprintf2(S(sz), ":YX7 %d         ", gs.nRayWidth); PrintFSz();
  PrintF("; Esoteric Ray column influence width\n");
  sprintf2(S(sz), ":YXx %d           ", gs.nThickAdjust); PrintFSz();
  PrintF("; Line thickness adjustment for vector formats\n");
  sprintf2(S(sz), ":YXgt %d          ", gs.nGifThread); PrintFSz();
  PrintF("; Threads writing animated GIFs [\"0\" for all cores]\n");
  sprintf2(S(sz), ":YXf #%06x     ", gs.nFontAll); PrintFSz();
  PrintF("; Fonts to use [text, signs, houses, planets, aspects, naks.]\n");
  sprintf2(S(sz), ":YXv %d %d %d      ", gs.nDecaType, gs.nDecaSize,
    gs.nDecaLine); PrintFSz();
  PrintF("; Wheel corner decoration [type, size %, line count]\n");
  sprintf2(S(sz), ":YXa %d          ", gs.nDashMax); PrintFSz();
  PrintF("; Dashedness limit in aspect lines drawn\n");
#ifdef PSCRIPT
  sprintf2(S(sz), ":YXp %d           ", gs.nOrient); PrintFSz();
  PrintF(
    "; PostScript paper orientation [\"-1\" portrait, \"1\" landscape]\n");
  sprintf2(S(sz), ":YXp0 %s ", SzLength(gs.xInch)); PrintFSz();
  sprintf2(S(sz), "%s ", SzLength(gs.yInch)); PrintFSz();
  PrintF("; PostScript paper X and Y sizes\n\n");
#endif
  // Load-bearing line order: every "%cX<flag>" line above is an off form
  // under the "_" prefix, and FSwitchF2 clears us.fGraphics for each of
  // those on load. This master line must stay the LAST graphics line the
  // writer emits, or a saved file's own flags would override the mode it
  // was saved in. (The Qt settings-file reader is immune -- it restores
  // us.fGraphics around the whole file -- but the console and Windows
  // builds read the flags as they come.)
  sprintf2(S(sz), "%cX               ", ChDashF(us.fGraphics)); PrintFSz();
  PrintF("; Graphics chart display [\"_X\" is text, \"=X\" is graphics]\n");
#endif
  PrintF("\n\n");

  PrintF("; MACROS:\n\n");
  fAny = fFalse;
  for (i = 0; i < is.cszMacro; i++)
    if (is.rgszMacro != NULL && FSzSet(is.rgszMacro[i])) {
      fAny = fTrue;
      sprintf2(S(sz), "-M0 %d ", i); PrintFSz();
      PrintQuotedParamSz(file, is.rgszMacro[i]);
      PrintF("\n");
    }
  if (!fAny)
    PrintF("; [No macros defined]\n");

#ifdef WIN
  PrintF("\n\n");
  PrintF("; WINDOWS MENUS:\n\n");
  fAny = fFalse;
  for (i = 0; i < cMacro; i++) {
    if (!wi.rgfM[i])
      continue;
    fAny = fTrue;
    sprintf2(S(sz), "-WM %d ", i+1); PrintFSz();
    GetMenuString(wi.hmenu, cmdMacro01 + i, sz, cchSzDef, MF_BYCOMMAND);
    for (pch = sz; *pch; pch++)
      if (*pch == '\t') {
        *pch = chNull;
        break;
      }
    PrintQuotedParamSz(file, sz);
    PrintF("\n");
  }
  for (i = 0; i < cMSub; i++) {
    if (!wi.rgfME[i])
      continue;
    fAny = fTrue;
    sprintf2(S(sz), "-WM0 %d ", i); PrintFSz();
    GetMenuString(wi.hmenuEdit, i+2, sz, cchSzDef, MF_BYPOSITION);
    PrintQuotedParamSz(file, sz);
    PrintF("\n");
  }
  if (!fAny)
    PrintF("; [No menus defined]\n");
  PrintF("\n\n");

  PrintF("; WINDOWS DEFAULTS:\n\n");
  sprintf2(S(sz), "-WN %4d ", wi.nTimerDelay); PrintFSz();
  PrintF("; Animation update delay in milliseconds\n");
  sprintf2(S(sz), "-Wx %d    ", wi.nAntialias); PrintFSz();
  PrintF("; Antialiasing line detail level "
    "[\"1\" is simplest, \"12\" is nicest   ]\n");
  sprintf2(S(sz), "%cWn      ", ChDashF(wi.fNoUpdate)); PrintFSz();
  PrintF("; Buffer redraws                 "
    "[\"=Wn\" buffers, \"_Wn\" on screen    ]\n");
  sprintf2(S(sz), "%cWh      ", ChDashF(wi.fHourglass)); PrintFSz();
  PrintF("; Hourglass cursor on redraw     "
    "[\"=Wh\" has hourglass, \"_Wh\" doesn't]\n");
  sprintf2(S(sz), "%cWt      ", ChDashF(wi.fNoPopup)); PrintFSz();
  PrintF("; Don't show popup messages      "
    "[\"=Wt\" doesn't show, \"_Wt\" shows   ]\n");
  sprintf2(S(sz), "%cWb      ", ChDashF(wi.fBmpWindow)); PrintFSz();
  PrintF("; Export bitmaps based on window "
    "[\"=Wb\" from window, \"_Wb\" created  ]\n");
#endif

#ifdef QT
  // The same settings, for this build. Windows reads its macro names back
  // out of the live Win32 menu; here they are held directly, so this is
  // the same information from a different place.
  //
  // -Wn, -Wt and -Wb are written now. They were left out while
  // NProcessSwitchesQt() accepted them as no-ops -- writing a switch this
  // build ignored would have claimed a round trip that did not happen --
  // but the File Settings dialog edits all three, so the effect was a
  // setting the GUI offers and no file could keep. The switches set the
  // flags, so they round trip.
  PrintF("\n\n");
  PrintF("; MENU NAMES:\n\n");
  fAny = fFalse;
  for (i = 0; i < cMacro; i++) {
    if (SzMacroNameQt(i) == NULL)
      continue;
    fAny = fTrue;
    sprintf2(S(sz), "-WM %d ", i+1); PrintFSz();
    PrintQuotedParamSz(file, SzMacroNameQt(i)); PrintF("\n");
  }
  for (i = 0; i < cMSub; i++) {
    if (SzMacroSubNameQt(i) == NULL)
      continue;
    fAny = fTrue;
    sprintf2(S(sz), "-WM0 %d ", i); PrintFSz();
    PrintQuotedParamSz(file, SzMacroSubNameQt(i)); PrintF("\n");
  }
  if (!fAny)
    PrintF("; [No menus renamed]\n");
  PrintF("\n\n");

  PrintF("; INTERFACE DEFAULTS:\n\n");
  sprintf2(S(sz), "-WN %4d ", NAnimDelayQt()); PrintFSz();
  PrintF("; Animation update delay in milliseconds\n");
  sprintf2(S(sz), "-Wx %d    ", NAntialiasQt()); PrintFSz();
  PrintF("; Antialiasing line detail level "
    "[\"1\" is simplest, \"12\" is nicest   ]\n");
  sprintf2(S(sz), "%cWh      ", ChDashF(FHourglassQt())); PrintFSz();
  PrintF("; Hourglass cursor on redraw     "
    "[\"=Wh\" has hourglass, \"_Wh\" doesn't]\n");
  sprintf2(S(sz), "%cWn      ", ChDashF(FNoUpdateQt())); PrintFSz();
  PrintF("; Buffer redraws                 "
    "[\"=Wn\" buffers, \"_Wn\" on screen    ]\n");
  sprintf2(S(sz), "%cWt      ", ChDashF(FNoPopupQt())); PrintFSz();
  PrintF("; Don't show popup messages      "
    "[\"=Wt\" doesn't show, \"_Wt\" shows   ]\n");
  sprintf2(S(sz), "%cWb      ", ChDashF(FBmpWindowQt())); PrintFSz();
  PrintF("; Export bitmaps based on window "
    "[\"=Wb\" from window, \"_Wb\" created  ]\n");
  sprintf2(S(sz), "-WI %d    ", NThemePrefQt()); PrintFSz();
  PrintF("; Interface theme                "
    "[\"0\" desktop, \"1\" light, \"2\" dark ]\n");
  PrintF("-WF "); PrintQuotedParamSz(file, SzConsoleFontQt());
  sprintf2(S(sz), " %d ", NConsoleFontSizeQt()); PrintFSz();
  PrintF("; Chart text font and size       "
    "[Empty name and 0 follow -Xs       ]\n");
  sprintf2(S(sz), "%cWFa     ", ChDashF(FConsoleAntialiasQt())); PrintFSz();
  PrintF("; Antialias the chart text font  "
    "[\"=WFa\" smooths it, \"_WFa\" doesn't]\n");
  PrintF("-WG "); PrintQuotedParamSz(file, SzMenuFontQt());
  sprintf2(S(sz), " %d ", NMenuFontSizeQt()); PrintFSz();
  PrintF("; Interface font and size        "
    "[Empty name and 0 follow desktop   ]\n");
  sprintf2(S(sz), "%cWGa     ", ChDashF(FMenuAntialiasQt())); PrintFSz();
  PrintF("; Antialias the interface font   "
    "[\"=WGa\" smooths it, \"_WGa\" doesn't]\n");
  sprintf2(S(sz), "%cWA      ", ChDashF(FSortObjAlphaQt())); PrintFSz();
  PrintF("; Aspect list sorts objects by "
    "name [\"=WA\" by name, \"_WA\" by number]\n");
#endif

  sprintf2(S(sz), "\n; %s\n", DEFAULT_INFOFILE); PrintFSz();
  fclose(file);
  return fTrue;
}


// Open all the Astrolog chart info files within the specified directory, and
// append their chart information to the chart list.

void OpenDir(CONST char *szDir)
{
#ifdef PC
  char szPath[cchSzMax], szFile[cchSzMax];
  struct _finddata_t fi;
  long hFile;
  flag fAll = us.fWriteOld, fHaveFile;

  // Only look at *.as extension files.
  sprintf2(S(szPath), "%s\\*.%s", szDir, !fAll ? "as" : "*");
  hFile = _findfirst(szPath, &fi);
  fHaveFile = (hFile != -1);
  while (fHaveFile) {
    if (fi.name[0] == '.' || (fi.attrib & _A_SUBDIR) != 0)
      goto LNext;
    // Skip over astrolog.as, atlas.as, and timezone.as if present.
    if (!fAll && (FEqSzI(fi.name, DEFAULT_INFOFILE) || FEqSzI(fi.name,
      DEFAULT_ATLASFILE) || FEqSzI(fi.name, DEFAULT_TIMECHANGE)))
      goto LNext;
    sprintf2(S(szFile), "%s\\%s", szDir, fi.name);
    if (!FInputData(szFile))
      break;
    if (!FAppendCIList(&ciCore))
      break;
LNext:
    fHaveFile = _findnext(hFile, &fi) == 0;
  }
  _findclose(hFile);
#else
  char szFile[cchSzLine], *pchFile, *pch;
  DIR *dir;
  struct dirent *ent;
  flag fAll = us.fWriteOld;

  dir = opendir(szDir);
  if (dir != NULL) {
    loop {
      ent = readdir(dir);
      if (ent == NULL)
        break;
      pchFile = ent->d_name;
      if (pchFile[0] == '.')
        continue;
      for (pch = pchFile; *pch; pch++)
        ;
      if (!fAll && !(pch - pchFile > 3 &&
        pch[-3] == '.' && pch[-2] == 'a' && pch[-1] == 's'))
        continue;
      // Skip over astrolog.as, atlas.as, and timezone.as if present.
      if (!fAll && (FEqSzI(pchFile, DEFAULT_INFOFILE) || FEqSzI(pchFile,
        DEFAULT_ATLASFILE) || FEqSzI(pchFile, DEFAULT_TIMECHANGE)))
        continue;
      sprintf2(S(szFile), "%s/%s", szDir, pchFile);
      if (!FInputData(szFile))
        break;
      if (!FAppendCIList(&ciCore))
        break;
    }
    closedir(dir);
  } else {
    sprintf2(S(szFile), "Directory '%s' not found.", szDir);
    PrintError(szFile);
  }
#endif
}


/*
******************************************************************************
** User Input Routines.
******************************************************************************
*/

// Convert a string to an integer.

int NFromSz(CONST char *sz)
{
  int n;
  flag fBinary, fNegative;
  CONST char *pch;

#ifdef EXPRESS
  // If string starts with "~" then parse the rest as an AstroExpression.
  if (sz[0] == '~')
    return NParseExpression(sz+1);
#endif
  if (sz[0] != '#')
    return atoi(sz);
  fBinary = (sz[1] == '#');
  fNegative = (sz[1 + fBinary] == '-');

  // Strings starting with "#" are considered hexadecimal numbers.
  // Strings starting with "##" are considered binary numbers.
  n = 0;
  for (pch = sz+1+fBinary+fNegative; *pch > ' '; pch++)
    n = fBinary ? ((n << 1) | (*pch == '1')) :
      ((n << 4) | NHex(ChUncap(*pch)));
  if (fNegative)
    neg(n);
  return n;
}


// Convert a string to a real number.

real RFromSz(CONST char *sz)
{
#ifdef EXPRESS
  // If string starts with "~" then parse the rest as an AstroExpression.
  if (sz[0] == '~')
    return RParseExpression(sz+1);
#endif
  return atof(sz);
}


// Given a string, return an index number corresponding to what the string
// indicates, based on a given parsing mode. In most cases this is mainly
// looking up a string in the appropriate array and returning the index.

int NParseSz(CONST char *szEntry, int pm)
{
  char szLocal[cchSzMax], ch0, ch1, ch2, ch3;
  CONST char *sz;
  int cch, n, i;

  // First strip off any leading or trailing spaces.
  for (cch = 0; cch < cchSzMax-1 && (szLocal[cch] = szEntry[cch]); cch++)
    ;
  szLocal[cch] = chNull;
  while (cch && szLocal[cch-1] <= ' ')
    szLocal[--cch] = chNull;
  for (sz = szLocal; *sz && *sz <= ' '; sz++, cch--)
    ;
#ifdef EXPRESS
  if (sz[0] == '~')
    return NParseExpression(sz+1);
#endif

  if (cch >= 3 - (pm == pmObject)) {
    ch0 = ChCap(sz[0]); ch1 = ChUncap(sz[1]); ch2 = ChUncap(sz[2]);
    switch (pm) {
    // Parse months, e.g. "February" or "Feb" -> 2 for February.
    case pmMon:
      for (i = 1; i <= cSign; i++)
        if (FMatchSz(sz, szMonth[i]))
          return i;
      break;
    // Parse planets, e.g. "Jupiter" or "Jup" -> 6 for Jupiter.
    case pmObject:
      ch3 = cch >= 3 ? ChUncap(sz[3]) : 0;
      for (i = 0; i <= cObj; i++) {
        if (FMatchSz(sz, szObjName[i]))
          return i;
        // Old style -o0 position files have "XXX:" format for planets.
        if (ch0 == szObjName[i][0] && ch1 == szObjName[i][1] &&
          ch2 == szObjName[i][2] && ch3 == ':')
          return i;
      }
      // Allow "Node" to match North Node for compatibility with version 5.40
      // and before, for when the object was called just "Node".
      // Allow "Star" to match first star for -YAm and -YAd switches.
      i = SzLookup(rgObjName, szEntry);
      if (i >= 0)
        return i;
      if (!FNumCh(sz[0]))
        return -1;
      break;
    // Parse aspects, e.g. "Conjunct" or "Con" -> 1 for the Conjunction.
    case pmAspect:
      for (i = 1; i <= cAspect2; i++)
        if (FMatchSz(sz, szAspectAbbrev[i]))
          return i;
      for (i = 1; i <= cAspect2; i++)
        if (FMatchSz(sz, szAspectName[i]))
          return i;
      i = SzLookup(rgAspectName, szEntry);
      if (i >= 0)
        return i;
      break;
    // Parse house systems, e.g. "Koch" or "Koc" -> 1 for Koch houses.
    case pmSystem:
      for (i = 0; i < cSystem; i++)
        if (FMatchSz(sz, szSystem[i]))
          return i;
      i = SzLookup(rgSystem, szEntry);
      if (i >= 0)
        return i;
      break;
    // Parse zodiac signs, e.g. "Scorpio" or "Sco" -> 8 for Scorpio.
    case pmSign:
      for (i = 1; i <= cSign; i++)
        if (FMatchSz(sz, szSignName[i]))
          return i;
      break;
    // Parse color indexes, e.g. "White" or "Whi" -> 15 for White.
    case pmColor:
      if (FMatchSz("Ray", sz)) {
        i = atoi(sz + 3);
        if (FBetween(i, 1, cRay))
          return kRayA[RAYT(i)];
      }
      for (i = 0; i < cColor2+5; i++)
        if (FMatchSz(sz, szColor[i]))
          return i;
      for (i = 0; i < cElem; i++)
        if (FMatchSz(sz, szElem[i]))
          return kElemA[i];
      for (i = 0; i <= cObj; i++)
        if (FMatchSz(sz, szObjName[i]))
          return kObjA[i];
      for (i = 1; i <= cAspect; i++)
        if (FMatchSz(sz, szAspectAbbrev[i]))
          return kAspA[ASPT(i)];
      if (ch0 == '#' && CchSz(sz) == 7) {
        i = 0;
        for (n = 1; sz[n]; n += 2)
          i = (i << 8) | (NHex(ChUncap(sz[n])) << 4) | NHex(ChUncap(sz[n+1]));
        i = Rgb(RgbB(i), RgbG(i), RgbR(i));
        return -i;
      }
      break;
    // Parse RGB color values, e.g. "255,0,0" or "#ff0000" for Red.
    case pmRGB:
      i = 0;
      if (ch0 == '#' && CchSz(sz) == 7) {
        for (n = 1; sz[n]; n += 2)
          i = (i << 8) | (NHex(ChUncap(sz[n])) << 4) | NHex(ChUncap(sz[n+1]));
      } else {
        for (n = 0;; n++) {
          i = (i << 8) | atoi(&sz[n]);
          while (sz[n] && sz[n] != ',')
            n++;
          if (sz[n] == chNull)
            break;
        }
      }
      i = Rgb(RgbB(i), RgbG(i), RgbR(i));
      return i;
    // Parse day of week, e.g. "Monday" or "Mon" -> 1 for Monday.
    case pmWeek:
      for (i = 0; i < cWeek; i++)
        if (FMatchSz(sz, szDay[i]))
          return i;
      return -1;
    }
  }
  n = NFromSz(sz);

  if (pm == pmYea) {
    // For years, process any "BCE" (or "BC.", "b.c.e", and variations) and
    // convert an example such as "5BC" to -4. For negative years, note the
    // difference of 1, as 1CE/AD was preceeded by 1BCE/BC, with no year 0.
    i = Max(cch-1, 0);
    if (i && sz[i] == '.')
      i--;
    if (i && ChCap(sz[i]) == 'E')
      i--;
    if (i && sz[i] == '.')
      i--;
    if (i && ChCap(sz[i]) == 'C')
      i--;
    if (i && sz[i] == '.')
      i--;
    if (i && ChCap(sz[i]) == 'B')
      n = 1 - n;
  }
  return n;
}


// Given a string, return a floating point number corresponding to what the
// string indicates, based on a given parsing mode, like above for integers.

real RParseSz(CONST char *szEntry, int pm)
{
  char szLocal[cchSzMax], *sz, *pch, ch, chT;
  int cch, i;
  flag fNeg = fFalse, fMeridian = fFalse;
  real r;

  // First strip off any leading or trailing spaces.
  for (cch = 0; cch < cchSzMax-1 && (szLocal[cch] = szEntry[cch]); cch++)
    ;
  szLocal[cch] = chNull;
  while (cch && szLocal[cch-1] <= ' ')
    szLocal[--cch] = chNull;
  for (sz = szLocal; *sz && *sz <= ' '; sz++, cch--)
    ;
#ifdef EXPRESS
  if (sz[0] == '~')
    return RParseExpression(sz+1);
#endif
  // Capitalize all letters.
  for (pch = sz; *pch; pch++)
    *pch = ChCap(*pch);
  ch = sz[0];

  if (pm == pmTim) {
    // For times, process "Noon" and "Midnight" (or just "N" and "M").
    if (ch == 'N')
      return 12.0;
    else if (ch == 'M')
      return 0.0;
  } else if (pm == pmDst) {
    // For the Daylight time flag, "Daylight", "Yes", and "True" (or just
    // their first characters) are all indications to be ahead one hour.
    if (ch == 'D' || ch == 'Y' || ch == 'T')
      return 1.0;
    // "Standard", "No", and "False" mean the normal zero offset.
    else if (ch == 'S' || ch == 'N' || ch == 'F')
      return 0.0;
    // Check for "Autodetect" Daylight time.
    else if (ch == 'A')
      return dstAuto;
  } else if (pm == pmZon) {
    // For time zones, see if the abbrev is in a table, e.g. "EST" -> 5.
    for (i = 0; i < cZone; i++)
      if (FEqSz(sz, szZon[i]))
        return rZon[i];
    // Allow "H" prefix for numeric zones, e.g. "H5W".
    if (ch == 'H' || ch == 'M') {
      fMeridian = (ch == 'M');
      sz++, cch--;
      ch = sz[0];
    }
    is.fZoneMeridian = fMeridian;
    // Negate the value for an "E" in the middle somewhere (e.g. "5E30").
    for (i = 0; i < cch; i++) {
      chT = sz[i];
      if (FCapCh(chT)) {
        if (chT == 'H') {  // So zones like "5HW30" work.
          sz[i] = ' ';
          continue;
        }
        if (chT == 'E')
          fNeg = fTrue;
        sz[i] = ':';
        break;
      }
    }
  } else if (pm == pmLon || pm == pmLat) {
    // For locations, negate the value for an "E" or "S" in the middle
    // somewhere (e.g. "105E30" or "27:40S") for eastern/southern values.
    for (i = 0; i < cch; i++) {
      chT = sz[i];
      if (FCapCh(chT)) {
        if (chT == 'E' || chT == 'S')
          fNeg = fTrue;
        sz[i] = ':';
        break;
      }
    }
  } else if (pm == pmOffset) {
    // For sidereal offsets, check for ayanamsa names.
    for (i = 0; *rgZodiacOffset[i].sz; i++)
      if (FMatchSz(sz, rgZodiacOffset[i].sz))
        return rgZodiacOffset[i].r;
  }

  // Anything still at this point should be in a numeric format.
  if (!(FNumCh(ch) || ch == '.' || ch == '+' ||
    (ch == '-' && (FNumCh(sz[1]) || sz[1] == '.'))))
    return rLarge;
  r = atof(sz);
  if (r < 0.0) {
    fNeg = fTrue;
    neg(r);
  }
  for (pch = sz; *pch && *pch != ':'; pch++)
    ;
  if (*pch == ':') {
    pch++;
    // Check for Astrodienst style MMSS with no separator between them.
    if (FNumCh(*pch) && FNumCh(pch[1]) && FNumCh(pch[2]) && FNumCh(pch[3]) &&
      !FNumCh(pch[4]) && pch[4] != ':') {
      i = atoi(pch);
      r += (real)(i / 100) / 60.0 + (real)(i % 100) / 3600.0;
    } else
      r += atof(pch) / 60.0;
    while (*pch && *pch != ':' && *pch != '\'')
      pch++;
    if (*pch == ':' || *pch == '\'')
      r += atof(pch+1) / (60.0*60.0);
  }
  if (fNeg)
    neg(r);
  if (fMeridian)
    r /= 15.0;

  if (pm == pmTim) {
    // Backtrack over any time suffix, e.g. "AM", "p.m." and variations.
    i = Max(cch-1, 0);
    if (i && sz[i] == '.')
      i--;
    if (i && sz[i] == 'M')
      i--;
    if (i && sz[i] == '.')
      i--;
    if (i) {
      chT = sz[i];
      // Adjust value appropriately if AM or PM suffix.
      if (chT == 'A')
        r = r >= 12.0 ? r-12.0 : r;
      else if (chT == 'P')
        r = r >= 12.0 ? r : r+12.0;
    }
  } else if (pm == pmZon) {
    // Check for "E" suffix for East of GMT.
    i = Max(cch-1, 0);
    if (sz[i] == 'E' || (cch >= 9 && sz[cch-4] == ' ' && sz[cch-5] == 'E'))
      neg(r);
  } else if (pm == pmElv) {
    // Check for "feet" or "ft" suffix for feet instead of meters.
    i = Max(cch-1, 0);
    if (sz[i] == 'F' || sz[i] == 'T')
      r *= rFtToM;
  } else if (pm == pmTmp) {
    // Check for "F" or "K" suffix for Fahrenheit/Kelvin instead of Celcius.
    i = Max(cch-1, 0);
    if (sz[i] == 'F')
      r = (r - 32.0) * 5.0/9.0;
    else if (sz[i] == 'K')
      r -= 273.15;
  } else if (pm == pmDist) {
    // Check for "mile" or "mi" suffix for miles instead of kilometers.
    i = Max(cch-1, 0);
    if (sz[i] == 'I' || sz[i] == 'E')
      r *= rMiToKm;
  } else if (pm == pmLength) {
    // Check for "cent" or "cm" suffix for centimeters instead of inches.
    i = Max(cch-1, 0);
    if (sz[i] == 'C' || sz[i] == 'M')
      r /= rInToCm;
  }
  return r;
}


#ifndef WIN
// Stop and wait for the user to enter a line of text given a prompt to
// display and a string buffer to fill with it.

// The size parameter is not decoration: three callers pass
// char[cchSzDef] (80) rather than cchSzMax (255) -- NInputRange,
// RInputRange, and the scroll pause in general.cpp.

void InputString(CONST char *szPrompt, char *sz, int cchMax)
{
  FILE *file;
  int cch;

  file = is.S; is.S = stdout;
  PrintSz(szPrompt);
  AnsiColor(kYellowA);
  PrintSz(" > ");
  AnsiColor(kDefault);
  if (fgets(sz, cchMax, stdin) == NULL) {    // Pressing Control+d terminates
    Terminate(tcForce);                      // the program on some systems.

    // Terminate() RETURNS under -0q, and fgets() leaves the buffer
    // untouched at EOF, so everything below would parse whatever the
    // caller's stack held. Give it a defined empty string.
    sz[0] = chNull;
    is.S = file;
    is.cchCol = 0;
    return;
  }
  cch = CchSz(sz);
  // A line longer than the buffer is refused whole. fgets() stops at the
  // buffer's end and leaves the rest of the line in stdin, where the next
  // read took it as the NEXT answer -- a long command line ran its tail as a
  // second command, and a long answer to a number prompt spilled into the
  // prompts after it. So read the rest of the line away and answer empty.
  if (cch >= cchMax-1 && sz[cch-1] != '\n') {
    // Unless the line ended exactly at the buffer's end: then only its
    // newline is left, and the line itself fits.
    int ch = getc(stdin);
    if (ch == '\n' || ch == EOF)
      goto LFits;
    while ((ch = getc(stdin)) != EOF && ch != '\n')
      ;
    is.S = file;
    PrintWarning("That line is too long, and was ignored.");
    sz[0] = chNull;
    is.cchCol = 0;
    return;
  }
LFits:
  while (cch > 0 && sz[cch-1] < ' ')
    cch--;
  sz[cch] = chNull;
  is.S = file;
  is.cchCol = 0;
}


// Prompt the user for a floating point value, parsing as appropriate, and
// make sure it conforms to the specified bounds before returning it.

int NInputRange(CONST char *szPrompt, int low, int high, int pm)
{
  char szLine[cchSzDef];
  int n;

  loop {
    InputString(szPrompt, S(szLine));
    n = NParseSz(szLine, pm);
    if (FBetween(n, low, high))
      return n;
    sprintf2(S(szLine), "Value %d out of range from %d to %d.", n, low, high);
    PrintWarning(szLine);
  }
}


// This is identical to above except it takes/returns floating point values.

real RInputRange(CONST char *szPrompt, real low, real high, int pm)
{
  char szLine[cchSzDef];
  real r;

  loop {
    InputString(szPrompt, S(szLine));
    r = RParseSz(szLine, pm);
    if (FBetween(r, low, high))
      return r;
    sprintf2(S(szLine), "Value %.0f out of range from %.0f to %.0f.",
      r, low, high);
    PrintWarning(szLine);
  }
}
#endif // WIN


// This important procedure gets all the parameters defining the chart that
// will be worked with later. Given a "filename", it gets from it all the
// pertinent chart information. This is more than just reading from a file.
// The procedure also takes care of the cases of prompting the user for the
// information and using the time functions to determine the date now. (The
// program considers these cases "virtual" files.) Finally, when reading from
// a real file, have to check if it was written in the -o0 or other formats.

flag FInputData(CONST char *szFile)
{
  FILE *file;
  char sz[cchSzMax], ch, *pch;
  int i;
  real k, l, m;
  flag fRet = fFalse;

  // The virtual filenames -i accepts in place of a real file, each one
  // copying a chart info kept by the program. A real file with one of
  // these names is unreachable, so the complete list lives in this one
  // table plus the three specials after it (and in -H's text for -i):
  // "nul" leaves the current info alone, "now" computes the present
  // moment, "tty" prompts interactively, and "__1" through "__6" copy
  // from the numbered chart slots, matched as a pattern below.

  static CONST struct {
    CONST char *szName;  // The virtual filename
    CONST CI *pci;       // The chart info it copies
  } rgvirtfile[] = {
    {szSetCore, &ciSave},  // "set": chart info saved earlier in session
    {"__t",     &ciTran},  // Transit event chart info
    {"__g",     &ciGreg},  // Gregorian calendar changeover date
    {"__d",     &ciDefa},  // The default chart info
  };

  if (FEqSz(szFile, szNulCore)) {
    is.fHaveInfo = fTrue;
    return fTrue;
  }
  for (i = 0; i < (int)(sizeof(rgvirtfile)/sizeof(*rgvirtfile)); i++)
    if (FEqSz(szFile, rgvirtfile[i].szName)) {
      is.fHaveInfo = fTrue;
      ciCore = *rgvirtfile[i].pci;
      return fTrue;
    }

  // If we are to read from the virtual file "__1" through "__6" then that
  // means copy the chart information from the specified chart slot.

  if (szFile[0] == '_' && szFile[1] == '_') {
    ch = szFile[2];
    if (FBetween(ch, '1', '0' + cRing) && szFile[3] == chNull) {
      is.fHaveInfo = fTrue;
      ciCore = *rgpci[ch - '0'];
      return fTrue;
    }
  }

#ifdef TIMEFUNC
  // If we are to read from the file "now" then that means use the time
  // functions to calculate the present date and time.

  if (FEqSz(szFile, szNowCore)) {
    is.fHaveInfo = fTrue;
    ciCore = ciDefa;
    GetTimeNow(&MM, &DD, &YY, &TT, SS, ZZ);
    return fTrue;
  }
#endif

#ifndef WIN
  // If we are to read from the file "tty" then that means prompt the user
  // for all the chart information.

  if (FEqSz(szFile, szTtyCore)) {
    file = is.S; is.S = stdout;
    if (!is.fNoSwitches) {
      // Temporarily disable an internal redirection of output to a file
      // because we always want user headers and prompts to be displayed.

      AnsiColor(kWhiteA);
      sprintf2(S(sz), "** %s version %s ", szAppName, szVersionCore); PrintSz(sz);
      sprintf2(S(sz), "(See '%cHc' switch for copyrights and credits.) **\n",
        chSwitch); PrintSz(sz);
      AnsiColor(kDefault);
      sprintf2(S(sz), "   Invoke as '%s %cH' for list of command line options.\n",
        SzProcessProgname(is.szProgName), chSwitch); PrintSz(sz);
    }

    MM = NInputRange("Enter month for chart (e.g. '3' 'Mar')",
      1, 12, pmMon);
    DD = NInputRange("Enter day   for chart (e.g. '1' '31') ",
      1, DayInMonth(MM, 0), pmDay);
    YY = NInputRange("Enter year  for chart (e.g. '2026')   ",
      -32000, 32000, pmYea);
    if (FBetween(YY, 0, 99)) {
      sprintf2(S(sz),
        "Assuming first century C.E. is really meant instead of %d.",
        1900 + YY);
      PrintWarning(sz);
    }
    TT = RInputRange("Enter time  for chart (e.g. '18:30' '6:30pm')  ",
      -2.0, 24.0, pmTim);
#ifdef ATLAS
    InputString("Enter name of city or location", S(sz));
    ciCore.loc = SzClone(sz);
    if (DisplayAtlasLookup(sz, 0, &i)) {
      ciCore.loc = SzClone(sz);      // DisplayAtlasLookup changes ciCore.loc.
      if (DisplayTimezoneChanges(is.rgae[i].izn, 0, &ciCore)) {
        sprintf2(S(sz), "Atlas data for %s: (%cT Zone %s) %s\n", SzCity(i),
          ChDst(SS), SzZone(ZZ),
          SzLocation(is.rgae[i].lon, is.rgae[i].lat));
        PrintSz(sz);
      } else
        PrintWarning("Couldn't get time zone data!");
    } else
      PrintWarning("Couldn't find anything in atlas matching location.");
#endif
    SS = RInputRange("Enter if Daylight time in effect (e.g. 'y' '1')",
      -24.0, 24.0, pmDst);
    ZZ = RInputRange("Enter time zone (e.g. '5W' 'ET' for Eastern)   ",
      -24.0, 24.0, pmZon);
    OO = RInputRange("Enter Longitude of place (e.g. '122W20')",
      -rDegHalf, rDegHalf, pmLon);
    AA = RInputRange("Enter Latitude  of place (e.g. '47N36') ",
      -rDegQuad, rDegQuad, pmLat);
    InputString("Enter name or title for chart ", S(sz));
    ciCore.nam = SzClone(sz);
#ifndef ATLAS
    InputString("Enter name of city or location", S(sz));
    ciCore.loc = SzClone(sz);
#endif
    PrintL();
    is.cchRow = 0;
    is.S = file;
    return fTrue;
  }
#endif // WIN

  // Now that the special cases are taken care of, can assume are to read from
  // a real file.

  file = FileOpen(szFile, 1, NULL, 0);
  if (file == NULL)
    return fFalse;
  if (!fgets(sz, cchSzMax, file))
    goto LDone;
  ch = sz[0];
  for (i = CchSz(sz); i > 0 && sz[i-1] < ' '; i--)
    ;
  if (i >= 0)
    sz[i] = chNull;
  fseek(file, 0, SEEK_SET);

  // Read the chart parameters from a standard command switch file.

  if (ch == '@') {
    if (!FProcessSwitchFile(szFile, file))
      goto LDone;

  // Read the chart parameters from an Astrological Exchange (AAF) file.

  } else if (ch == '#') {
    is.fHaveInfo = fTrue;
    if (!FProcessAAFFile(szFile, file))
      goto LDone;

  // Read the chart parameters from a Quick*Chart file.

  } else if (i == 100 || i == 101) {
    is.fHaveInfo = fTrue;
    if (!FProcessQuickFile(szFile, file))
      goto LDone;

  // Read the chart parameters from a Astrodatabank file.

  } else if (ch == '<') {
    is.fHaveInfo = fTrue;
    if (!FProcessADBFile(szFile, file))
      goto LDone;

  // Read the chart parameters from a Solar Fire export text file.

  } else if (ch == '\n') {
    is.fHaveInfo = fTrue;
    if (!FProcessSFTextFile(szFile, file))
      goto LDone;

  // Read the chart parameters from an iCalendar file.

  } else if (ch == 'B') {
    is.fHaveInfo = fTrue;
    if (!FProcessCalendarFile(szFile, file))
      goto LDone;

  // Read the chart info from an older style -o list of seven numbers.

  } else if (FNumCh(ch)) {
    is.fHaveInfo = fTrue;
    SS = 0.0;
    if (fscanf(file, "%d%d%d", &MM, &DD, &YY) < 3 ||
      fscanf(file, "%lf%lf%lf%lf", &TT, &ZZ, &OO, &AA) < 4) {
      PrintWarning("Old style chart info file ended early.");
      goto LDone;
    }
    TT = DecToDeg(TT); ZZ = DecToDeg(ZZ);
    OO = DecToDeg(OO); AA = DecToDeg(AA);
    if (!FValidCIField("old style chart info file"))
      goto LDone;
    ciCore.nam = ciCore.loc = (char *)"";
    if (!us.fWriteOld) {
      // Set chart name to filename (minus path and extension) unless -Yo on.
      sprintf2(S(sz), "%s", szFile);
      for (pch = sz; *pch; pch++)
        ;
      while (pch > sz && *pch != '/' && *pch != '\\' && *pch != '.')
        pch--;
      if (*pch == '.') {
        *pch = chNull;
        while (pch > sz && *pch != '/' && *pch != '\\' && *pch != '.')
          pch--;
      }
      if (*pch == '/' || *pch == '\\')
        pch++;
      ciCore.nam = SzClone(pch);
    }

  // Read the actual chart positions from a file produced with -o0 switch.

  } else if (ch == 'S') {
    is.fHaveInfo = fTrue;
    MM = -1;

    // Hack: A negative month value means the chart parameters are invalid,
    // hence -o0 is in effect and we can assume the chart positions are
    // already in memory so we don't have to calculate them later.

    for (i = 1; i <= oNorm; i++) {
      if (fscanf(file, szFmtScanTok "%lf%lf%lf", sz, &k, &l, &m) < 4) {
        PrintWarning("Old style position file ended early.");
        goto LDone;
      }
      planet[i] = Mod((l-1.0)*30.0+k+m/60.0);
      if (fscanf(file, szFmtScanTok "%lf%lf", sz, &k, &l) < 3) {
        PrintWarning("Old style position file ended early.");
        goto LDone;
      }
      if ((m = k+l/60.0) > rDegHalf)
        m = rDegMax - m;
      planetalt[i] = m;
      ret[i] = sz[1] == 'D' ? 1.0 : -1.0;

      // -o0 files from versions 3.05 and before don't have the Uranians in
      // them. Be prepared to skip over them in old files for compatibility.

      if (i == oVtx) {
        while (getc(file) >= ' ')
          ;
        if ((ch = getc(file)) != 'H')
          i = cuspHi;
        else
          i = cObj;
      }
      if (i == oNod)
        i = oFor-1;
      else if (i == oFor)
        i = oLil-1;
      else if (i == oLil)
        i = oEP -1;
      else if (i == oEP)
        i = oVtx-1;
    }
    for (i = 1; i <= cSign/2; i++) {
      if (fscanf(file, szFmtScanTok "%lf%lf%lf", sz, &k, &l, &m) < 4) {
        PrintWarning("Old style position file ended early.");
        goto LDone;
      }
      chouse[i+6] = Mod((chouse[i] = Mod((l-1.0)*30.0+k+m/60.0))+rDegHalf);
    }
    for (i = 1; i <= cSign; i++)
      planet[cuspLo-1+i] = chouse[i];
    planet[oMC] = planet[oLil]; planet[oNad] = Mod(planet[oMC]  + rDegHalf);
    planet[oAsc] = planet[oEP]; planet[oDes] = Mod(planet[oAsc] + rDegHalf);
    planet[oSou] = Mod(planet[oNod] + rDegHalf); ret[oSou] = ret[oNod];

  } else {
    sprintf2(S(sz),
      "The chart info file is not in any valid format (character %d).",
      (int)ch);
    PrintWarning(sz);
    goto LDone;
  }

  fRet = fTrue;
LDone:
  fclose(file);
  return fRet;
}


#ifdef JPLWEB
/*
******************************************************************************
** Network IO Routines.
******************************************************************************
*/

#ifdef WINANY
#include <urlmon.h>  // For URLDownloadToFile()
#endif

// Download a Web page from a URL to the specified file.

flag GetURL(const char *szUrl, const char *szFile)
{
  char sz[cchSzLine];
#ifdef WINANY
  HRESULT hr;

  hr = URLDownloadToFile(NULL, szUrl, szFile, 0, NULL);
  if (!FAILED(hr))
    return fTrue;
  sprintf2(S(sz), "Failed to download '%s' (error %08x)\n", szUrl, (uint)hr);
#elif defined(QT)
  // Qt Network: real TLS, a timeout, a Cancel button, an error message
  // that says which thing went wrong, and no shell anywhere near it.
  // FGetUrlQt() reports its own failures, so nothing to add here.
  return FGetUrlQt(szUrl, szFile);
#else
  // No HTTP client in this build, so shell out. Note this needs wget
  // installed, blocks with no timeout, and hands a URL to system().
  sprintf2(S(sz), "wget -q -O %s \"%s\"", szFile, szUrl);
  if (system(sz) == 0)
    return fTrue;
  sprintf2(S(sz), "Failed to download '%s'\n", szUrl);
#endif
  PrintWarning(sz);
  return fFalse;
}


// A small cache of Horizons replies, keyed on the exact URL.
//
// Without this every chart cast refetches, because GetJPLHorizons() is
// called from ComputeEphem() once per object per cast -- so a chart with
// three JPL bodies hits a public NASA service three times on every redraw,
// and animating one hammers it continuously. Measured before the cache:
// three identical lookups in a row cost 469ms, 367ms and 451ms.
//
// The URL already encodes everything the answer depends on -- the body,
// the three instants, the center, and whether the position is topocentric
// -- so it is the honest key: change the chart and the key changes with
// it, and no staleness is possible.
//
// What is cached is the *raw* reply, not the finished numbers, because
// us.fTruePos adjusts those afterwards and is not part of the URL; two
// callers can legitimately want different answers from one download.
//
// A fixed ring rather than an allocated one, so it cannot grow without
// bound and never reaches the unfreed-allocation count at exit.

#define cJPLCache 64

static struct {
  char szUrl[cchSzLine*2];
  PT3R pt[3];
  char szName[cchSzMax];
} rgjc[cJPLCache];
static int cjcUsed = 0, ijcNext = 0;

static flag FJPLCacheGet(CONST char *szUrl, PT3R *pt, char *szName,
  int cchMax)
{
  int i, j;

  for (i = 0; i < cjcUsed; i++)
    if (FEqSz(szUrl, rgjc[i].szUrl)) {
      for (j = 0; j < 3; j++)
        pt[j] = rgjc[i].pt[j];
      sprintf2(szName, cchMax, "%s", rgjc[i].szName);
      return fTrue;
    }
  return fFalse;
}

static void FJPLCachePut(CONST char *szUrl, CONST PT3R *pt,
  CONST char *szName)
{
  int j;

  if (CchSz(szUrl) >= cchSzLine*2)
    return;
  sprintf2(S(rgjc[ijcNext].szUrl), "%s", szUrl);
  for (j = 0; j < 3; j++)
    rgjc[ijcNext].pt[j] = pt[j];
  sprintf2(S(rgjc[ijcNext].szName), "%s", szName);
  ijcNext = (ijcNext + 1) % cJPLCache;
  if (cjcUsed < cJPLCache)
    cjcUsed++;
}

// The suite's way to answer a Horizons fetch with no network: a reply put
// here is what GetJPLHorizonsAt() reads back for that exact URL, so a
// whole cast through the horizons source can run offline. Defined in every
// build, not under QTTEST: the Windows build compiles this file ONCE,
// without QTTEST, for both binaries (tools/msvc-build-qt.cmd, which says
// the same of FailIndexQt()), and its test link failed on it (LNK2019).
void JPLCachePutTest(CONST char *szUrl, CONST PT3R *pt, CONST char *szName)
{
  FJPLCachePut(szUrl, pt, szName);
}


// Given a JPL object index, compute its geocentric position and velocity
// vectors. Similar to FSwissPlanet() but does a JPL Horizons Web query
// instead of calling Swiss Ephemeris to compute the position.

// Compose the Horizons query for one body at one instant. Split out of
// GetJPLHorizons() so that it takes its instant and its site as ARGUMENTS
// rather than reading ciCore and us: that is what lets a recorded reply be
// replayed against the client offline, because a fixture is only worth
// something if the question that produced it can be reproduced exactly.
// EPHEMERIS_PLUGINS_PLAN.md phase 6h.
//
// The three instants are the query's own: t-5min, t, t+6min at a 5 minute
// step, so one request returns exactly 3 rows and the rates below are a
// finite difference across the outer two. That batching is why the fixture
// corpus needs one request per body rather than one per body per instant.
void SzUrlJPLHorizons(int id, CONST CI *pciBase, flag fTopo, real lonSite,
  real latSite, real elvSite, char *szUrl, int cchUrl)
{
  char szLine[cchSzLine], szMon[3][4], *pch, *pch2, ch;
  CI ci[3];
  real sec[3], rSec;
  int hr[3], min[3], i;
  flag fSemicolon;

  // Determine time range to get ephemeris for.
  for (i = 0; i < 3; i++) {
    ci[i] = *pciBase;
    AddTime(&ci[i], 2, 0);     // Sanitize time if hour out of range
    if (i <= 0)
      AddTime(&ci[i], 2, -5);  // Subtract 5 minutes
    else if (i >= 2)
      AddTime(&ci[i], 2, 6);   // Add at least 5 minutes
    sprintf2(S(szMon[i]), "%.3s", szMonth[ci[i].mon]);
    for (pch = szMon[i]; *pch; pch++)
      *pch = ChCap(*pch);
    // Minute and second both come from ONE seconds-past-the-hour value,
    // nudged once. They used to be computed from two different roundings
    // of the same quantity -- the minute truncated from RFract()*60, the
    // second from RFract()*3600 + rSmall -- and the two disagreed by a
    // whole minute wherever the subtraction lost the last bits. 12:00
    // minus five minutes is 11.916666666666666, whose RFract()*60 is
    // 54.99999999999997, so the query asked for 11:54:00 while meaning
    // 11:55:00. Both ends shifted, so the window kept its 11 minute
    // span and its three rows at a 5 minute step -- and the MIDDLE row,
    // the one the position is read from, landed one minute before the
    // chart's own instant. Every Horizons position was a minute early;
    // for the Moon that is about 33 arcseconds. The rates were unharmed,
    // since they difference the outer two rows and that span is right
    // either way, which is why nothing downstream ever looked wrong.
    rSec = RFract(RAbs(ci[i].tim))*3600.0 + rSmall;
    hr[i] = NFloor(ci[i].tim);
    min[i] = (int)(rSec / 60.0);
    sec[i] = RMod(rSec, 60.0);
  }

  // Compose URL to download from internet.
  if (fTopo) {
    // No space after the "=": it went out raw and unencoded, because the
    // hand encoder below only expands ' and ;. A space is not legal in a
    // query string, and the value Horizons then read began with one.
    sprintf2(S(szLine), "COORD_TYPE='GEODETIC'&"
      "SITE_COORD='%lf,%lf,%lf'&",
      -lonSite, latSite, elvSite / 1000.0);
  } else
    *szLine = chNull;
  fSemicolon = FBetween(id, nMillion, nMillion*2-1);
  // The documented current endpoint. Its parameter names are the same
  // as the old horizons_batch.cgi and "format=text" returns the same
  // plain text, so the parse below is unchanged -- verified by fetching
  // both with identical parameters and diffing: same target line, same
  // CSV rows, same $$SOE marker.
  sprintf2(szUrl, cchUrl, "https://ssd.jpl.nasa.gov/api/horizons.api?format=text&"
    "COMMAND='%d%s'&"
    "OBJ_DATA='YES'&"
    "MAKE_EPHEM='YES'&"
    "TABLE_TYPE='OBSERVER'&"
    "CENTER='%s'&%s"
    "START_TIME='%d-%s-%02d%%20%d:%02d:%lf'&"
    "STOP_TIME='%d-%s-%02d%%20%d:%02d:%lf'&"
    "STEP_SIZE='5%%20min'&"
    "QUANTITIES='21,31'&"
    "CSV_FORMAT='YES'",
    fSemicolon ? id - nMillion : id, fSemicolon ? ";" : "",
    !fTopo ? "500" : "coord@399", szLine,
    ci[0].yea, szMon[0], ci[0].day, hr[0], min[0], sec[0],
    ci[2].yea, szMon[2], ci[2].day, hr[2], min[2], sec[2]);
  for (pch = szUrl; *pch; pch++)
    ;
  for (pch--; pch >= szUrl; pch--) {
    ch = *pch;
    if (ch != '\'' && ch != ';')
      continue;
    // Encode ' and ; characters in the URL to %NN format. Check the
    // shift fits first: each encoding grows the string by 2 bytes, and
    // szUrl is a fixed cchSzLine*2 buffer. If it would not fit, leave
    // the character unencoded rather than writing past the end.
    for (pch2 = pch; *pch2; pch2++)
      ;
    if (pch2 + 2 >= szUrl + cchUrl)
      continue;
    for (pch2 += 2; pch2 >= pch; pch2--)
      *pch2 = *(pch2 - 2);
    pch[0] = '%';
    if (ch == '\'') {
      pch[1] = '2'; pch[2] = '7';
    } else {
      pch[1] = '3'; pch[2] = 'B';
    }
  }
}


// Read one Horizons "format=text" reply into its three rows and the target
// name. Takes an open stream rather than a filename so that a RECORDED
// reply can be driven through the very same parser the client uses -- the
// whole point of the split. Returns false when the reply does not carry
// three rows, which is what a Horizons error page, a truncated download and
// an unknown body all look like from here.
flag FParseJPLHorizons(FILE *file, PT3R *pt, char *szName, int cchName)
{
  char szLine[cchSzLine], *pch;
  int phase = -1, i;

  *szName = chNull;
  loop {
    if (!FReadSzLineSkip(file, szLine, cchSzLine))
      break;
    if (FBetween(phase, 0, 2)) {
      // Parse ephemeris data for one instant of time.
      for (i = 0, pch = szLine; i < 3 && *pch; pch++)
        if (*pch == ',')
          i++;
      sscanf(pch, "%lf,%lf,%lf", &pt[phase].z, &pt[phase].x, &pt[phase].y);
      phase++;
      if (phase >= 3)
        break;
    } else if (FEqRgch(szLine, "$$SOE", 5, fTrue)) {
      // Search for start of ephemeris data.
      phase = 0;
    } else if (phase < 0 && FEqRgch(szLine, "Target body name: ", 18, fTrue)) {
      // Search for JPL name of body this ephemeris is for.
      i = 0;
      for (pch = szLine+18; *pch && i < cchName-1 &&
        !(pch[0] == ' ' && (pch[1] == ' ' || pch[1] == '(')); pch++)
        szName[i++] = *pch;
      szName[i] = chNull;
    }
  }
  return phase >= 3;
}


// The instant and the site are an ARGUMENT here, not the ciCore global.
// The wrapper below passes ciCore, which is what every caller did until
// the horizons source was written -- and that was correct only because
// ComputeEphem() is called once per cast with the moment ciCore already
// carries. Nothing stated the equivalence and nothing checked it; the
// suite checks it now, and a fetcher that takes its instant can be asked
// for a second one.

// Whether the last fetch failed before any answer came: no network, a
// timeout, or the user's Cancel -- as against Horizons refusing one body,
// which says nothing about the next.
flag fJPLNoAnswer = fFalse;

flag GetJPLHorizonsAt(int id, CONST CI *pci, real *obj, real *objalt,
  real *dir, real *dist, real *diralt, real *dirlen, char *szOut)
{
  char szUrl[cchSzLine*2], szName[cchSzMax];
  PT3R pt[3];
  FILE *file;
  real len[3], rT;
  int i;
  flag fOk;

  SzUrlJPLHorizons(id, pci, us.fTopoPos, pci->lon, pci->lat,
    us.elvDef, S(szUrl));
  // A reply we already have is the fastest and politest kind.
  fJPLNoAnswer = fFalse;
  if (FJPLCacheGet(szUrl, pt, S(szName)))
    goto LProcess;

  // Said by GetURL() already. Reading on would say it twice, with the name
  // of a file nobody has heard of.
  if (!GetURL(szUrl, szFileJPLCore)) {
    fJPLNoAnswer = fTrue;
    return fFalse;
  }

  // Process downloaded file.
  file = FileOpen(szFileJPLCore, 1, NULL, 0);
  if (file == NULL) {
    // Error message printed inside FileOpen().
    return fFalse;
  }
  fOk = FParseJPLHorizons(file, pt, S(szName));
  fclose(file);
#ifdef WINANY
  _unlink(szFileJPLCore);
#else
  remove(szFileJPLCore);
#endif
  if (!fOk) {
    if (!is.fNoEphFile) {
      is.fNoEphFile = fTrue;
      PrintWarning("Failed to get positions from " szFileJPLCore);
    }
    return fFalse;
  }

  FJPLCachePut(szUrl, pt, szName);

LProcess:
  // Process planet data. Reached either way: what is cached is the
  // raw reply, and us.fTruePos below is not part of the cache key.
  for (i = 0; i < 3; i++) {
    // Convert speed of light in min to AU.
    len[i] = pt[i].z / (1440.0*rDayInYear) * rLYToAU;
  }
  *obj = pt[1].x;
  *objalt = pt[1].y;
  *dir = (pt[2].x - pt[0].x) * 144.0;
  *dist = len[1];
  *diralt = (pt[2].y - pt[0].y) * 144.0;
  *dirlen = (len[2] - len[0]) * 144.0;
  if (us.fTruePos) {
    rT = pt[1].z / 1440.0;
    *obj += *dir * rT;
    *objalt += *diralt * rT;
    *dist += *dirlen * rT;
  }
  if (szOut != NULL)
    CopyRgchToSz(szName, CchSz(szName)+1, szOut, cchSzMax);
  return fTrue;
}


flag GetJPLHorizons(int id, real *obj, real *objalt, real *dir, real *dist,
  real *diralt, real *dirlen, char *szOut)
{
  return GetJPLHorizonsAt(id, &ciCore, obj, objalt, dir, dist, diralt,
    dirlen, szOut);
}
#endif // JPLWEB

/* io.cpp */
