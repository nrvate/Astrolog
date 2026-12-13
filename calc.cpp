/*
** Astrolog (Version 8.00) File: calc.cpp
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


/*
******************************************************************************
** Julian Day Calculations.
******************************************************************************
*/

// Given a month, day, and year, convert it into a single Julian day value,
// i.e. the number of days passed since a fixed reference date.

long MdyToJulian(int mon, int day, int yea)
{
#ifdef MATRIX
  if (FEphLegacyCast())
    return MatrixMdyToJulian(mon, day, yea);
#endif
#ifdef EPHEM
  int fGreg = fTrue;
  double jd;

  if (yea < ciGreg.yea || (yea == ciGreg.yea &&
    (mon < ciGreg.mon || (mon == ciGreg.mon && day < ciGreg.day))))
    fGreg = fFalse;
#ifdef SWISS
  jd = SwissJulDay(mon, day, yea, 12.0, fGreg) + rRound;
#endif
  return (long)RFloor(jd);
#else
  return 0;        // Shouldn't ever be reached.
#endif // EPHEM
}


// Like above but return a fractional Julian time given the extra info.

real MdytszToJulian(int mon, int day, int yea, real tim, real dst, real zon)
{
  dst = DstReal(dst);
  return (real)MdyToJulian(mon, day, yea) + (tim + zon - dst) / 24.0;
}


// Set the date a progressed chart progresses to, given as a local calendar
// date and time. is.JDp gets the moment in the default zone, as it always
// did, but that is provisional: CastChart() recomputes it in the zone of
// the chart being progressed, with Daylight Saving as in effect there on
// the target date. See is.ciProg.

void SetProgressTarget(int mon, int day, int yea, real tim)
{
  SetCI(is.ciProg, mon, day, yea, tim, ciDefa.dst, ciDefa.zon,
    ciDefa.lon, ciDefa.lat);
  is.ciProg.nam = is.ciProg.loc = NULL;
  is.JDp = is.JDpTarget = MdytszToJulian(mon, day, yea, tim,
    ciDefa.dst, ciDefa.zon);
}


// Take a Julian day value, and convert it back into the corresponding month,
// day, and year.

void JulianToMdy(real JD, int *mon, int *day, int *yea)
{
#ifdef EPHEM
  double tim;
#endif

#ifdef MATRIX
  if (FEphLegacyCast()) {
    MatrixJulianToMdy(JD, mon, day, yea);
    return;
  }
#endif
#ifdef SWISS
  SwissRevJul(JD, JD >= 2299171.0 /* Oct 15, 1582 */, mon, day, yea, &tim);
  return;
#endif
  *mon = mJan; *day = 1; *yea = 2026;
}


/*
******************************************************************************
** House Cusp Calculations.
******************************************************************************
*/

// Compute 3D houses for 3D Campanus or the default case where houses are 12
// equal sized wedges covering the celestial sphere. Basically the same as
// doing local horizon, giving coordinates relative to prime vertical.

real RHousePlaceIn3DCore(real rLon, real rLat)
{
  real lon, lat;

  lon = Tropical(rLon); lat = rLat;
  EclToEqu(&lon, &lat);
  lon = Mod(cp0.lonMC - lon + rDegQuad);
  if (us.nHouse3D == hmPrime) {
    if (!us.fRefract)
      EquToLocal(&lon, &lat, -Lat);
    else {
      EquToLocal(&lon, &lat, rDegQuad - Lat);
      lat = SwissRefract(lat);
      CoorXform(&lon, &lat, -rDegQuad);
    }
  } else if (us.nHouse3D == hmHorizon)
    EquToLocal(&lon, &lat, rDegQuad - Lat);
  lon = rDegMax - lon;
  return Mod(lon + rSmall);
}


// Compute 3D houses, or the house postion of a 3D location. Given a zodiac
// position and latitude, return the house position as a decimal number, which
// includes how far through the house the coordinates are.

real RHousePlaceIn3D(real rLon, real rLat)
{
  real deg, rRet;
  int i, di;

  // Campanus houses arranged along the prime vertical are equal sized in 3D,
  // as are a couple other combinations, and so are a simple case to handle.
  deg = RHousePlaceIn3DCore(rLon, rLat);
  if ((us.nHouseSystem == hsCampanus && us.nHouse3D == hmPrime) ||
    (us.nHouseSystem == hsHorizon && us.nHouse3D == hmHorizon) ||
    (us.nHouseSystem == hsMeridian && us.nHouse3D == hmEquator))
    return deg;

  // Determine which 3D house the prime vertical degree falls within.
  di = MinDifference(chouse3[1], chouse3[2]) >= 0.0 ? 1 : -1;
  i = 0;
  do {
    i++;
  } while (!(i >= cSign ||
    (deg >= chouse3[i] && deg < chouse3[Mod12(i + di)]) ||
    (chouse3[i] > chouse3[Mod12(i + di)] &&
    (deg >= chouse3[i] || deg < chouse3[Mod12(i + di)]))));
  if (di < 0)
    i = Mod12(i - 1);
  rRet = Mod(ZFromS(i) + MinDistance(chouse3[i], deg) /
    MinDistance(chouse3[i], chouse3[Mod12(i + 1)]) * 30.0);
  return rRet;
}


// This is a subprocedure of ComputeInHouses(). Given a zodiac position,
// return which of the twelve houses it falls in. Remember that a special
// check has to be done for the house that spans 0 degrees Aries.

int NHousePlaceIn(real rLon, real rLat)
{
  int i, di;

  // Special processing for 3D houses.
  if (us.fHouse3D && rLat != 0.0)
    return SFromZ(RHousePlaceIn3D(rLon, rLat));

  // This loop also works when house positions decrease through the zodiac.
  rLon = Mod(rLon + rSmall);
  di = MinDifference(chouse[1], chouse[2]) >= 0.0 ? 1 : -1;
  i = 0;
  do {
    i++;
  } while (!(i >= cSign ||
    (rLon >= chouse[i] && rLon < chouse[Mod12(i + di)]) ||
    (chouse[i] > chouse[Mod12(i + di)] &&
    (rLon >= chouse[i] || rLon < chouse[Mod12(i + di)]))));
  if (di < 0)
    i = Mod12(i - 1);
  return i;
}


// For each object in the chart, determine what house it belongs in.

void ComputeInHouses(void)
{
  int i;

  // First determine 3D house cusp offsets.
  if ((us.nHouseSystem == hsCampanus && us.nHouse3D == hmPrime) ||
    (us.nHouseSystem == hsHorizon && us.nHouse3D == hmHorizon) ||
    (us.nHouseSystem == hsMeridian && us.nHouse3D == hmEquator)) {
    // 3D Campanus cusps are always equal sized wedges when distributed
    // along the prime vertical, as are a couple of other combinations.
    for (i = 1; i <= cSign; i++)
      chouse3[i] = ZFromS(i);
  } else
    for (i = 1; i <= cSign; i++)
      chouse3[i] = RHousePlaceIn3DCore(chouse[i], 0.0);

  // Loop over each object and place it.
  for (i = 0; i <= is.nObj; i++)
    inhouse[i] = NHousePlaceIn(planet[i], planetalt[i]);

  // Avoid roundoff error by setting houses of objects known definitively.
  if (us.fHouse3D) {
    // 3D wedges that are equal sized should always be in corresponding house.
    if ((us.nHouseSystem == hsCampanus && us.nHouse3D == hmPrime) ||
      (us.nHouseSystem == hsHorizon && us.nHouse3D == hmHorizon) ||
      (us.nHouseSystem == hsMeridian && us.nHouse3D == hmEquator)) {
      for (i = cuspLo; i <= cuspHi; i++)
        if ((us.nHouse3D == hmPrime || (i != oAsc && i != oDes)) &&
          FNearR(chouse[i - cuspLo + 1], planet[i]))
          inhouse[i] = i - cuspLo + 1;
    // 3D angles for most systems should always be in the corresponding house.
    } else if (us.fHouseAngle) {
      if (us.nHouse3D == hmPrime) {
        for (i = cuspLo; i <= cuspHi; i += 3)
          if (FNearR(chouse[i - cuspLo + 1], planet[i]))
            inhouse[i] = i - cuspLo + 1;
      } else {
        for (i = cuspLo+4; i <= cuspHi; i += 6)
          if (FNearR(chouse[i - cuspLo + 1], planet[i]))
            inhouse[i] = i - cuspLo + 1;
      }
    }
    if (us.nHouse3D == hmHorizon && FNearR(chouse[7], planet[oVtx]))
      inhouse[oVtx] = 7;
    else if (us.nHouse3D == hmEquator && FNearR(chouse[1], planet[oEP]))
      inhouse[oEP] = 1;
  }
}


// Generic function to compute any of the various Equal house systems, in
// which all houses are an equal 30 degrees in size.

void HouseEqualGeneric(real rOffset)
{
  int i;

  for (i = 1; i <= cSign; i++)
    chouse[i] = Mod(ZFromS(i) + rOffset);
}


// Compute the cusp positions using the Porphyry house system.

void HousePorphyry(real Asc)
{
  int i;
  real rQuad, rSeg;

  rQuad = MinDistance(is.MC, Asc);
  rSeg = rQuad / 3.0;
  for (i = 0; i < 3; i++)
    chouse[sCap + i] = Mod(is.MC + rSeg*(real)i);
  rSeg = (rDegHalf - rQuad) / 3.0;
  for (i = 0; i < 3; i++)
    chouse[sLib + i] = Mod(Asc + rSeg*(real)i + rDegHalf);
  for (i = 1; i <= 6; i++)
    chouse[i] = Mod(chouse[6 + i] + rDegHalf);
}


// The Sripati house system is like the Porphyry system except each house
// starts in the middle of the previous house as defined by Porphyry.

void HouseSripati(void)
{
  int i;
  real rgr[cSign+1];

  HousePorphyry(is.Asc);
  for (i = 1; i <= cSign; i++)
    rgr[i] = chouse[i];
  for (i = 1; i <= cSign; i++)
    chouse[i] = Midpoint(rgr[i], rgr[Mod12(i-1)]);
}


// Compute the cusp positions using the Alcabitius house system.

void HouseAlcabitius(void)
{
  real rDecl, rSda, rSna, r, rLon;
  int i;

  rDecl = RAsin(RSinD(is.OB) * RSinD(is.Asc));
  r = -RTanD(AA) * RTan(rDecl);
  rSda = DFromR(RAcos(r));
  rSna = rDegHalf - rSda;
  chouse[sLib] = is.RA - rSna;
  chouse[sSco] = is.RA - rSna*2.0/3.0;
  chouse[sSag] = is.RA - rSna/3.0;
  chouse[sCap] = is.RA;
  chouse[sAqu] = is.RA + rSda/3.0;
  chouse[sPis] = is.RA + rSda*2.0/3.0;
  for (i = sLib; i <= sPis; i++) {
    r = RFromD(Mod(chouse[i]));
    // The transformation below is also done in CuspMidheaven().
    rLon = RAtn(RTan(r)/RCosD(is.OB));
    if (rLon < 0.0)
      rLon += rPi;
    if (r > rPi)
      rLon += rPi;
    chouse[i] = Mod(DFromR(rLon)+is.rSid);
  }
  for (i = sAri; i <= sVir; i++)
    chouse[i] = Mod(chouse[i+6]+rDegHalf);
}


// This is a newer house system similar in philosophy to Porphyry houses, and
// therefore (at least in the past) has also been called Neo-Porphyry. Instead
// of just trisecting the difference in each quadrant, do a smooth sinusoidal
// distribution of the difference around all the cusps. Note that middle
// houses become 0 sized if a quadrant is <= 30 degrees.

void HousePullenSinusoidalDelta(real Asc)
{
  real rQuad, rDelta;
  int iHouse;

  // Solve equations: x+n + x + x+n = q, x+3n + x+4n + x+3n = 180-q.
  rQuad = MinDistance(is.MC, Asc);
  rDelta = (rQuad - rDegQuad)/4.0;
  chouse[sLib] = Mod(Asc+rDegHalf); chouse[sCap] = is.MC;
  if (rQuad >= 30.0) {
    chouse[sAqu] = Mod(chouse[sCap] + 30.0 + rDelta);
    chouse[sPis] = Mod(chouse[sAqu] + 30.0 + rDelta*2.0);
  } else
    chouse[sAqu] = chouse[sPis] = Midpoint(chouse[sCap], Asc);
  if (rQuad <= 150.0) {
    chouse[sSag] = Mod(chouse[sCap] - 30.0 + rDelta);
    chouse[sSco] = Mod(chouse[sSag] - 30.0 + rDelta*2.0);
  } else
    chouse[sSag] = chouse[sSco] = Midpoint(chouse[sCap], chouse[sLib]);
  for (iHouse = sAri; iHouse < sLib; iHouse++)
    chouse[iHouse] = Mod(chouse[iHouse+6] + rDegHalf);
}


// This is a new house system very similar to Sinusoidal Delta. Instead of
// adding a sine wave offset, multiply a sine wave ratio.

void HousePullenSinusoidalRatio(real Asc)
{
  real qSmall, rRatio, rRatio3, xHouse, rLo, rHi;
  int iHouse, dir;

  // Start by determining the quadrant sizes.
  qSmall = MinDistance(is.MC, Asc);
  dir = qSmall <= rDegQuad ? 1 : -1;
  if (dir < 0)
    qSmall = rDegHalf - qSmall;

#if TRUE
  // Solve equations: rx + x + rx = q, xr^3 + xr^4 + xr^3 = 180-q. Solve
  // quartic for r, then compute x given 1st equation: x = q / (2r + 1).
  if (qSmall > 0.0) {
    rLo = (2.0*pow(qSmall*qSmall - 270.0*qSmall + 16200.0, 1.0/3.0)) /
      pow(qSmall, 2.0/3.0);
    rHi = RSqr(rLo + 1.0);
    rRatio = 0.5*rHi +
      0.5*RSqr(-6.0*(qSmall-120.0)/(qSmall*rHi) - rLo + 2.0) - 0.5;
  } else
    rRatio = 0.0;
  rRatio3 = rRatio * rRatio * rRatio;
  xHouse = qSmall / (2.0 * rRatio + 1.0);

#else
  // Can also solve equations empirically. Given candidate for r, compute x
  // given 1st equation: x = q / (2r + 1), then compare both against 2nd:
  // 2xr^3 + xr^4 = 180-q, to see whether current r is too large or small.
  // Before binary searching, first keep doubling rHi until too large.

  real qLarge = rDegHalf - qSmall, rRatio4;
  flag fBinarySearch = fFalse;

  rLo = rRatio = 1.0;
  loop {
    rRatio = fBinarySearch ? (rLo + rHi) / 2.0 : rRatio * 2.0;
    rRatio3 = rRatio * rRatio * rRatio; rRatio4 = rRatio3 * rRatio;
    xHouse = qSmall / (2.0 * rRatio + 1.0);
    if ((fBinarySearch && (rRatio <= rLo || rRatio >= rHi)) || xHouse <= 0.0)
      break;
    if (2.0 * xHouse * rRatio3 + xHouse * rRatio4 >= qLarge) {
      rHi = rRatio;
      fBinarySearch = fTrue;
    } else if (fBinarySearch)
      rLo = rRatio;
  }
#endif

  // xHouse and rRatio have been calculated. Fill in the house cusps.
  if (dir < 0)
    neg(xHouse);
  chouse[sAri] = Asc; chouse[sCap] = is.MC;
  chouse[sLib] = Mod(Asc + rDegHalf);
  chouse[sCap + dir]   = Mod(chouse[sCap]                + xHouse * rRatio);
  chouse[sCap + dir*2] = Mod(chouse[Mod12(sCap + dir*3)] - xHouse * rRatio);
  chouse[sCap - dir]   = Mod(chouse[sCap]                - xHouse * rRatio3);
  chouse[sCap - dir*2] = Mod(chouse[Mod12(sCap - dir*3)] + xHouse * rRatio3);
  for (iHouse = sTau; iHouse < sLib; iHouse++)
    chouse[iHouse] = Mod(chouse[iHouse+6] + rDegHalf);
}



// Calculate the house cusp positions, using the specified system. Note this
// is only called when Swiss Ephemeris is NOT computing the houses.

// A set of house cusps must go around the circle exactly once: the twelve
// gaps between consecutive cusps sum to 360 degrees. Five systems fail that
// toward the pole -- Topocentric, Campanus and Regiomontanus on both
// engines, APC and Savard-A on the Swiss one -- returning cusps whose gaps
// sum to 1080, 1800, 3240 or 3960, so the cusps circle three to eleven
// times and house assignment is meaningless rather than merely odd. The
// existing guard above covered Placidus and Koch only, and keyed on the
// polar circle rather than on the result.
//
// Checking the RESULT rather than listing systems and latitudes is what
// makes this one check serve both engines, and it will catch a system that
// starts failing without anyone adding it to a list.
//
// A zero-width house counts as degenerate too, with one family exempt.
// Pullen (S.Delta) collapses two cusps onto one degree ON PURPOSE when a
// quadrant is under 30 degrees wide -- see HousePullenSinusoidalDelta,
// "chouse[sAqu] = chouse[sPis] = Midpoint(...)" -- because three houses
// will not fit in it. That is Astrolog's own author writing a degenerate
// case, so the three systems built by that function are skipped.
//
// Sunshine is not in that category, and the Swiss Ephemeris source says
// so itself. swehouse.cpp falls back to Porphyry inside the polar circle
// for Placidus (line 1831), Koch (1251) and Regiomontanus (1628), and its
// Sunshine dispatch has the same fallback ready at line 1175 -- but the
// polar check that would trigger it is commented out in BOTH Sunshine
// solutions (2919 Makransky, 3055 Treindl):
//
//     // if (90 - fabs(lat) <= ecl) {
//     //   strcpy(hsp->serr, "Sunshine in polar circle not allowed");
//     //   return ERR;
//     // }
//
// Astrolog asks for 'I', the Treindl solution, so it gets cusps the
// library's own guard was written to refuse. Third-party code is out of
// scope here (REFACTORING.md non-goals); this check is the boundary our
// code presents to it, which is in scope, and it produces exactly the
// Porphyry fallback that file uses everywhere else.

flag FEnsureHousePartition(int housesystem)
{
  char sz[cchSzDef];
  real rSum = 0.0, rGap, rGapMin = rDegMax;
  flag fCollapseOk;
  int i;

  fCollapseOk = (housesystem == hsSineDelta ||
    housesystem == hsSineDeltaEP || housesystem == hsSineDeltaVtx);
  for (i = 1; i <= cSign; i++) {
    rGap = chouse[i == cSign ? 1 : i+1] - chouse[i];
    if (rGap < 0.0)
      rGap += rDegMax;
    if (rGap < rGapMin)
      rGapMin = rGap;
    rSum += rGap;
  }
  // 0.001 degrees is 3.6 arcseconds. A house narrower than that is
  // degenerate by any reading, and the threshold matches the one the
  // oracle's leg 4b sweep uses so the two cannot disagree about what
  // counts -- they did once, and the guard silently passed a Sunshine
  // chart whose narrowest house was a rounding error wide.
  if (RAbs(rSum - rDegMax) < 0.01 && (fCollapseOk || rGapMin >= 0.001))
    return fFalse;
  sprintf2(S(sz),
    "The %s system of houses is not defined at extreme latitudes.",
    szSystem[housesystem]);
  PrintWarning(sz);
  HousePorphyry(is.Asc);
  is.nHouseSystem = hsPorphyry;
  return fTrue;
}


void ComputeHouses(int housesystem)
{
  char sz[cchSzDef];
  real Vtx;

  // Don't allow polar latitudes if system not defined in polar zones.
  if ((housesystem == hsPlacidus || housesystem == hsKoch) &&
    RAbs(AA) >= rDegQuad - is.OB) {
    sprintf2(S(sz),
      "The %s system of houses is not defined at extreme latitudes.",
      szSystem[housesystem]);
    PrintWarning(sz);
    housesystem = hsPorphyry;
  }

  // Flip the Ascendant or MC if it falls in the wrong half of the zodiac.
  if (MinDifference(is.MC, is.Asc) < 0.0) {
    if (us.fPolarAsc)
      is.MC = Mod(is.MC + rDegHalf);
    else
      is.Asc = Mod(is.Asc + rDegHalf);
  }
  Vtx = Mod(is.Vtx + rDegHalf);

  switch (housesystem) {
#ifdef MATRIX
  case hsPlacidus:      HousePlacidus();       break;
  case hsKoch:          HouseKoch();           break;
  case hsCampanus:      HouseCampanus();       break;
  case hsMeridian:      HouseMeridian();       break;
  case hsRegiomontanus: HouseRegiomontanus();  break;
  case hsMorinus:       HouseMorinus();        break;
  case hsTopocentric:   HouseTopocentric();    break;
#endif
  case hsEqual:         HouseEqualGeneric(is.Asc);          break;
  case hsPorphyry:      HousePorphyry(is.Asc); break;
  case hsAlcabitius:    HouseAlcabitius();     break;
  case hsEqualMC:       HouseEqualGeneric(is.MC + rDegQuad);        break;
  case hsSineRatio:     HousePullenSinusoidalRatio(is.Asc); break;
  case hsSineDelta:     HousePullenSinusoidalDelta(is.Asc); break;
  case hsWhole:         HouseEqualGeneric((real)((SFromZ(is.Asc)-1)*30));          break;
  case hsVedic:         HouseEqualGeneric(is.Asc - 15.0);          break;
  case hsSripati:       HouseSripati();        break;

  // New experimental house systems follow:
  case hsWholeMC:       HouseEqualGeneric((real)((SFromZ(is.MC)-1)*30) + rDegQuad);        break;
  case hsVedicMC:       HouseEqualGeneric(is.MC + rDegQuad - 15.0);        break;
  case hsEqualBalanced: HouseEqualGeneric(Midpoint(is.Asc, is.MC) + 45.0);  break;
  case hsWholeBalanced: HouseEqualGeneric((real)((SFromZ(Midpoint(is.Asc, is.MC) + 15.0)-1)*30 + 30.0));  break;
  case hsVedicBalanced: HouseEqualGeneric(Midpoint(is.Asc, is.MC) + 30.0);  break;
  case hsEqualEP:       HouseEqualGeneric(is.EP);        break;
  case hsWholeEP:       HouseEqualGeneric((real)((SFromZ(is.EP)-1)*30));        break;
  case hsVedicEP:       HouseEqualGeneric(is.EP - 15.0);        break;
  case hsEqualVertex:   HouseEqualGeneric(is.Vtx + rDegHalf);    break;
  case hsWholeVertex:   HouseEqualGeneric((real)((SFromZ(is.Vtx + rDegHalf)-1)*30));    break;
  case hsVedicVertex:   HouseEqualGeneric(is.Vtx + rDegHalf - 15.0);    break;
  case hsPorphyryEP:    HousePorphyry(is.EP);  break;
  case hsPorphyryVtx:   HousePorphyry(Vtx);    break;
  case hsSineRatioEP:   HousePullenSinusoidalRatio(is.EP); break;
  case hsSineRatioVtx:  HousePullenSinusoidalRatio(Vtx);   break;
  case hsSineDeltaEP:   HousePullenSinusoidalDelta(is.EP); break;
  case hsSineDeltaVtx:  HousePullenSinusoidalDelta(Vtx);   break;
  default:              HouseEqualGeneric(0.0);
    housesystem = hsNull;
  }
  is.nHouseSystem = housesystem;
  FEnsureHousePartition(housesystem);
}


/*
******************************************************************************
** Star Position Calculations.
******************************************************************************
*/

// This is used by the chart calculation routine to calculate the positions
// of the fixed stars. Since stars don't move much in the sky over time,
// getting their positions is mostly just reading info from an array and
// converting it to the correct reference frame. However, have to add in
// the correct precession for the tropical zodiac.

void ComputeStars(real t, real Off)
{
#ifdef MATRIX
  int i;
  real x, y, z;
#endif

  // Read in star positions.

#ifdef SWISS
  if (FEphSpeeds() && !us.fMatrixStar)
    SwissComputeStars(t, fFalse);
  else
#endif
  {
#ifdef MATRIX
    for (i = 1; i <= cStar; i++) {
      x = rStarData[i*6-6]; y = rStarData[i*6-5]; z = rStarData[i*6-4];
      planet[oNorm+i] = x*rDegMax/24.0 + y*15.0/60.0 + z*0.25/60.0;
      x = rStarData[i*6-3]; y = rStarData[i*6-2]; z = rStarData[i*6-1];
      if (x < 0.0) {
        neg(y); neg(z);
      }
      planetalt[oNorm+i] = x + y/60.0 + z/60.0/60.0;
      // Convert to ecliptic zodiac coordinates.
      EquToEcl(&planet[oNorm+i], &planetalt[oNorm+i]);
      planet[oNorm+i] = Mod(planet[oNorm+i] + rEpoch2000 + Off);
      if (!us.fSidereal)
        ret[oNorm+i] = !us.fVelocity ? rDegMax/25765.0/rDayInYear : 1.0;
      SphToRec(cp0.dist[oNorm+i], planet[oNorm+i], planetalt[oNorm+i],
        &space[oNorm+i].x, &space[oNorm+i].y, &space[oNorm+i].z);
    }
#endif
  }
}


// Given the list of computed planet positions, sort and compose the final
// index list based on what order the planets are supposed to be printed in.

void SortPlanets()
{
  int i, j;
#ifdef EXPRESS
  real rgrSort[oNorm1];
  flag fCare1, fCare2;
#endif

  // By default, objects are displayed in object index order.
  for (i = 0; i <= cObj; i++)
    rgobjList[i] = rgobjList2[i] = i;

#ifdef EXPRESS
  // Adjust indexes used for display with AstroExpressions.
  if (FSzSet(us.szExpSort)) {
    for (i = 0; i <= oNorm; i++) {
      ExpSetN(iLetterZ, i);
      ParseExpression(us.szExpSort);
      rgrSort[i] = RExpGet(iLetterZ);
    }

    // Sort adjusted list to determine final display ordering.
    for (i = 1; i <= oNorm; i++) {
      j = i-1;
      loop {
        fCare1 = !ignore[rgobjList[j]] || !ignore2[rgobjList[j]];
        fCare2 = !ignore[rgobjList[j+1]] || !ignore2[rgobjList[j+1]];
        if (!(j >= 0 && ((!fCare1 && fCare2) || (fCare1 == fCare2 &&
          rgrSort[rgobjList[j]] > rgrSort[rgobjList[j+1]]))))
          break;
        SwapN(rgobjList[j], rgobjList[j+1]);
        j--;
      }
    }
  }
#endif

  // Now take the list of computed star positions, and sort and compose the
  // final index list based on what order the stars are supposed to be printed
  // in. Only sort if one of the special -U subswitches is in effect.

  if (us.nStarSort > 0)
  for (i = starLo+1; i <= starHi; i++) {
    j = i-1;

    // Compare star names for -Un switch.
    if (us.nStarSort == 'n') while (j >= starLo && NCompareSz(
      szObjDisp[rgobjList[j]], szObjDisp[rgobjList[j+1]]) > 0) {
      SwapN(rgobjList[j], rgobjList[j+1]);
      j--;

    // Compare star brightnesses for -Ub switch.
    } else if (us.nStarSort == 'b') while (j >= starLo &&
      rStarBright[rgobjList[j]-oNorm] > rStarBright[rgobjList[j+1]-oNorm]) {
      SwapN(rgobjList[j], rgobjList[j+1]);
      j--;

    // Compare star zodiac locations for -Uz switch.
    } else if (us.nStarSort == 'z') while (j >= starLo &&
      planet[rgobjList[j]] > planet[rgobjList[j+1]]) {
      SwapN(rgobjList[j], rgobjList[j+1]);
      j--;

    // Compare star latitudes for -Ul switch.
    } else if (us.nStarSort == 'l') while (j >= starLo &&
      planetalt[rgobjList[j]] < planetalt[rgobjList[j+1]]) {
      SwapN(rgobjList[j], rgobjList[j+1]);
      j--;

    // Compare star distances for -Ud switch.
    } else if (us.nStarSort == 'd') while (j >= starLo &&
      cp0.dist[rgobjList[j]] > cp0.dist[rgobjList[j+1]]) {
      SwapN(rgobjList[j], rgobjList[j+1]);
      j--;

    // Compare star velocities for -Uv switch.
    } else if (us.nStarSort == 'v') while (j >= starLo &&
      ret[rgobjList[j]] < ret[rgobjList[j+1]]) {
      SwapN(rgobjList[j], rgobjList[j+1]);
      j--;
    }
  }

  // Produce reverse lookup table mapping object index to its print order.
  for (i = 0; i <= cObj; i++)
    rgobjList2[rgobjList[i]] = i;
}


/*
******************************************************************************
** Chart Calculation.
******************************************************************************
*/

// Given a zodiac degree, transform it into its Decan sign, in which each
// sign is trisected into the three signs of its element. For example:
// 1 Aries -> 3 Aries, 10 Leo -> 0 Sagittarius, 25 Sagittarius -> 15 Leo.

real Decan(real deg)
{
  int sign;
  real unit;

  sign = SFromZ(deg);
  unit = deg - ZFromS(sign);
  sign = Mod12(sign + 4*((int)RFloor(unit/10.0)));
  unit = (unit - RFloor(unit/10.0)*10.0)*3.0;
  return ZFromS(sign)+unit;
}


// Given a zodiac degree, transform it into its Dwad sign, in which each
// sign is divided into twelfths, starting with its own sign. For example:
// 15 Aries -> 0 Libra, 10 Leo -> 0 Sagittarius, 20 Sagittarius -> 0 Leo.

real Dwad(real deg)
{
  int sign;
  real unit;

  sign = SFromZ(deg);
  unit = deg - ZFromS(sign);
  sign = Mod12(sign + ((int)RFloor(unit/2.5)));
  unit = (unit - RFloor(unit/2.5)*2.5)*12.0;
  return ZFromS(sign)+unit;
}


// Given a zodiac degree, transform it into its Navamsa position, in which
// each sign is divided into ninths, which determines the number of signs
// after a base element sign to use. Degrees within signs are unaffected.

real Navamsa(real deg)
{
  int sign, sign2;
  real unit;

  sign = SFromZ(deg);
  unit = deg - ZFromS(sign);
  sign2 = Mod12((((sign-1) & 3)^(2*FOdd(sign-1)))*3 + (int)(unit*0.3) + 1);
  return ZFromS(sign2) + unit;
}


CONST int rgnTermEgypt[cSign*2] = {
  0x66855, 0x64357, 0x86853, 0x43675, 0x66576, 0x36457, 0x76674, 0x54367,
  0x65766, 0x64735, 0x7a472, 0x34657, 0x68772, 0x73645, 0x74856, 0x54367,
  0xc5454, 0x64375, 0x77844, 0x36475, 0x76755, 0x34657, 0xc4392, 0x46357};
CONST int rgnTermPtolemy[cSign*2] = {
  0x68754, 0x64357, 0x87744, 0x43675, 0x77745, 0x36475, 0x67773, 0x56347,
  0x67665, 0x73465, 0x76566, 0x34675, 0x65856, 0x74635, 0x68763, 0x56437,
  0x86565, 0x64375, 0x66765, 0x43657, 0x66855, 0x73465, 0x86664, 0x46357};

// Return the planet associated with a degree of the zodiac. Can do decan
// rulerships, Chaldean decans, Egyptian terms, or Ptolemaic terms.

int ObjTerm(real pos, int nType)
{
  CONST TBLSIG *rgRules;
  CONST int *rgTerm;
  int nRet = 0, sig = SFromZ(pos) - 1, deg, i, d = 0, n;

  if (nType <= 0) {
    rgRules = RgRules();
    nRet = (*rgRules)[SIGT(SFromZ(Decan(pos)))];
  } else if (nType == 1) {
    n = ((int)pos)/10%7;
    nRet = (0x5143276 >> (6-n)*4) & 15;
  } else if (nType >= 2) {
    rgTerm = (nType == 2 ? rgnTermEgypt : rgnTermPtolemy);
    deg = (int)pos - sig*30;
    for (i = 0; i < 5; i++) {
      n = (rgTerm[sig*2] >> (4-i)*4) & 15;
      d += n;
      if (deg < d) {
        nRet = (rgTerm[sig*2+1] >> (4-i)*4) & 15;
        break;
      }
    }
    Assert(i < 5);
  }
#ifdef EXPRESS
  // Notify AstroExpression a term is about to be calculated.
  if (!us.fExpOff && FSzSet(us.szExpDecan2)) {
    ExpSetN(iLetterX, nType);
    ExpSetR(iLetterY, pos);
    ExpSetN(iLetterZ, nRet);
    ParseExpression(us.szExpDecan2);
    nRet = NExpGet(iLetterZ);
    if (!FBetween(nRet, 0, cObj))
      nRet = 0;
  }
#endif
  return nRet;
}


// Transform rectangular coordinates in x, y to polar coordinates.

void RecToPol(real x, real y, real *a, real *r)
{
  *r = RLength2(x, y);
  *a = RAngle(x, y);
}


// Transform spherical to rectangular coordinates in x, y, z.

void SphToRec(real r, real azi, real alt, real *rx, real *ry, real *rz)
{
  real rT;

  *rz = r *RSinD(alt);
  rT  = r *RCosD(alt);
  *rx = rT*RCosD(azi);
  *ry = rT*RSinD(azi);
}


// Convert 3D rectangular to spherical coordinates.

void RecToSph3(real rx, real ry, real rz, real *azi, real *alt)
{
  real ang, rad;

  RecToPol(rx, ry, &ang, &rad);
  *azi = DFromR(ang);
  ang = RAngleD(rad, rz);
  // Ensure latitude is from -90 to +90 degrees.
  if (ang > rDegHalf)
    ang -= rDegMax;
  *alt = ang;
}


// Do a coordinate transformation: Given a longitude and latitude value,
// return the new longitude and latitude values that the same location would
// have, were the equator tilted by a specified number of degrees. In other
// words, do a pole shift! This is used to convert among ecliptic, equatorial,
// and local coordinates, each of which have zero declination in different
// planes. In other words, take into account the Earth's axis.

void CoorXform(real *azi, real *alt, real tilt)
{
  real x, y, a1, l1;
  real sinalt, cosalt, sinazi, sintilt, costilt;

  *azi = RFromD(*azi); *alt = RFromD(*alt); tilt = RFromD(tilt);
  sinalt = RSin(*alt); cosalt = RCos(*alt); sinazi = RSin(*azi);
  sintilt = RSin(tilt); costilt = RCos(tilt);

  x = cosalt * sinazi * costilt - sinalt * sintilt;
  y = cosalt * RCos(*azi);
  l1 = RAngle(y, x);
  a1 = cosalt * sinazi * sintilt + sinalt * costilt;
  a1 = RAsin(a1);
  *azi = DFromR(l1); *alt = DFromR(a1);
}


// Fast version of CoorXform() in which the slow trigonometry values have
// already been computed. Useful when doing many transforms in a row.

void CoorXformFast(real *azi, real *alt, real sinazi, real cosazi,
  real sinalt, real cosalt, real sintilt, real costilt)
{
  real x, y, a1, l1;

  x = cosalt * sinazi * costilt - sinalt * sintilt;
  y = cosalt * cosazi;
  l1 = RAngle(y, x);
  a1 = cosalt * sinazi * sintilt + sinalt * costilt;
  a1 = RAsin(a1);
  *azi = DFromR(l1); *alt = DFromR(a1);
}


// Convert an ecliptic position to equatorial, or vice versa. Unlike
// CoorXform(), this also converts their velocities. There are options to
// actually edit the horizontal and/or vertical components of the position.

void EclToEquDir(real *azi, real *alt, real *azidir, real *altdir,
  flag fDoLon, flag fDoLat, flag fEclToEqu)
{
  real aziT = *azi, altT = *alt, azidirT, altdirT;

  azidirT = Mod(aziT + *azidir/12.0);
  altdirT =     altT + *altdir/12.0;
  if (fEclToEqu) {
    EclToEqu(&aziT, &altT);
    EclToEqu(&azidirT, &altdirT);
  } else {
    EquToEcl(&aziT, &altT);
    EquToEcl(&azidirT, &altdirT);
  }
  if (fDoLon) {
    *azi = aziT;
    *azidir = MinDifference(aziT, azidirT) * 12.0;
  }
  if (fDoLat) {
    *alt = altT;
    *altdir = (altdirT - altT) * 12.0;
  }
}


// Another subprocedure of the ComputeEphem() routine. Convert the final
// rectangular coordinates of a planet to zodiac position and latitude.

void ProcessPlanet(int ind, real aber)
{
  real ang, rad;

  RecToPol(space[ind].x, space[ind].y, &ang, &rad);
  planet[ind] = Mod(DFromR(ang) - aber + is.rSid);
  RecToPol(rad, space[ind].z, &ang, &rad);
  if (us.objCenter == oSun && ind == oSun)
    ang = 0.0;
  ang = DFromR(ang);
  // Ensure latitude is from -90 to +90 degrees.
  while (ang > rDegQuad)
    ang -= rDegHalf;
  while (ang < -rDegQuad)
    ang += rDegHalf;
  planetalt[ind] = ang;
}


#ifdef EPHEM
#ifdef JPLWEB
CONST int rgObjJPL[cThing+1] = {0/*399*/, 10, 301,
  199, 299, 499, 599, 699, 799, 899, 999, nMillion + 2060,
  nMillion + 1, nMillion + 2, nMillion + 3, nMillion + 4, 0, 0, 0};
#define FJPL(f) (f)
#else
#define FJPL(f) fFalse
#endif

// Return whether ComputeEphem() should skip computing object i entirely.
// Each if is one reason to skip, checked in the order the old inline
// condition chain OR'd them together.

flag FSkipEphem(int i, int objCentCalc, flag fJPLPla)
{
  // Restricted, and nothing else needs it: the Sun, Moon, and Earth are
  // always computed, as is a Node whose opposite Node is unrestricted,
  // and any object some forced midpoint is defined upon.
  if (ignore[i] && i > oMoo && (i != oNod || ignore[oSou]) &&
    !FObjMidSource(i))
    return fTrue;

  // Not a physical thing with an ephemeris position.
  if (!FThing(i))
    return fTrue;

  // The center of the computation has no position of its own, except
  // when JPL Horizons does its own centering, or the Swiss Ephemeris is
  // computing a barycentric Earth.
  if (i == objCentCalc && !fJPLPla &&
    !(objCentCalc == oEar && us.fBarycenter))
    return fTrue;

  // JPL Horizons mode has no Earth entry in rgObjJPL[]: the Earth is
  // the center its queries are made from, not an object of its own.
  if (fJPLPla && i == oEar)
    return fTrue;

  return fFalse;
}


// Whether object i's row comes from a geocentric, light-time-uncorrected
// source on this cast -- the JPL Horizons one today. Two questions in
// one, and only the first was ever written down: WHICH objects that
// source can serve, and WHETHER it is the one being asked.
//
// The id mapping is ephhorizons.cpp's single table (NEphHorizonsId), so
// the answer to "does this source serve object i" has one definition
// rather than the four copies that used to sit in this function -- and
// they were not quite four copies, which is the point: two of them also
// counted the EARTH, and a reader comparing them had to notice that.
//
// fEarthToo is that difference, kept explicit. The Earth is never
// FETCHED from Horizons (it is the center the queries are made from, and
// JPL refuses it as degenerate), but the shift and relocate rules below
// must still treat it as belonging to that source, because its position
// was synthesised from the source's Sun and carries the source's frame.

static flag FObjGeoSrc(int i, flag fJPLPla, flag fEarthToo)
{
#ifdef JPLWEB
  if (fEarthToo && fJPLPla && i == oEar)
    return fTrue;
  if (NEphHorizonsId(i) == ephNoIdHor)
    return fFalse;
  // A custom slot configured as a Horizons body is that source's
  // whatever the chain says; a main object is only when the chain's head
  // is the one that answers this way.
  return FCust(i) || fJPLPla;
#else
  return fFalse;
#endif
}


// Re-center a geocentric, light-time-uncorrected row set on the cast's
// own center: the host-owned emulation of the one capability JPL
// Horizons does not have (EPHCAPS fGeoUncorrected,
// EPHEMERIS_PLUGINS_PLAN.md phase 6h step 2).
//
// This is cross-object arithmetic -- an object's new position is a
// function of the Earth's and the Sun's rows, not of its own -- and it
// lived inside ComputeEphem()'s per-object loop until 2026-09-20, where
// it worked only because i ascends and oEar < oSun, so the Earth's arm
// had always run by the time any planet's did. Nothing in the code said
// so. Taking the whole row set at once states the dependency instead of
// relying on it, and is what lets a source answer rows in any order --
// which is what FRead() over a remote plugin actually does.
//
// Earth's own RATES are deliberately not touched. In this path the Earth
// is skipped by FSkipEphem(), so ret[oEar], retalt[oEar] and retlen[oEar]
// are still the Matrix values ComputePlanets() left in place before
// ComputeEphem() ran, and the arithmetic below has always read them.
// That is load-bearing, not incidental: computing them here instead
// would move every Horizons position.

void EphEmulateGeoRows(CONST EPHGEOROWS *pgr, int objCentCalc, int imax)
{
  int i;
  real r1, r2, r3, r4, r5, r6, objPla, altPla, objEar, altEar, rT;
  PT3R ptPla, ptEar, vEar;

  // Nothing to do when the cast is already in the source's own frame.
  if (objCentCalc == oEar)
    return;

  // The Earth first, and alone, because every object below reads the
  // result: heliocentric Earth is opposite the geocentric Sun. The Sun's
  // own row stays geocentric here, as it always has -- the central
  // object is set opposite the Earth by ComputeEphem() further down.
  for (i = oEar; i <= Min(oSun, imax); i++) {
    if (!pgr->rgf[i] || FNodal(i))
      continue;
    PtNeg2(space[oEar], space[oSun]);
    ProcessPlanet(oEar, 0.0);
  }

  for (i = oSun + 1; i <= imax; i++) {
    if (!pgr->rgf[i] || FNodal(i))
      continue;
    r1 = pgr->rgr[i][0]; r2 = pgr->rgr[i][1]; r3 = pgr->rgr[i][2];
    r4 = pgr->rgr[i][3]; r5 = pgr->rgr[i][4]; r6 = pgr->rgr[i][5];

    PtAdd2(space[i], space[oEar]);
    ProcessPlanet(i, is.rSid);

    // Compute Earth's motion vector, to get Earth's true position.
    ptEar = space[oEar]; objEar = planet[oEar]; altEar = planetalt[oEar];
    SphToRec(PtLen(space[oEar]) + retlen[oEar], Mod(planet[oEar] +
      is.rSid + ret[oEar]), planetalt[oEar] + retalt[oEar],
      &space[oEar].x, &space[oEar].y, &space[oEar].z);
    ProcessPlanet(oEar, is.rSid);
    vEar = space[oEar]; PtSub2(vEar, ptEar);
    space[oEar] = ptEar; planet[oEar] = objEar; planetalt[oEar] = altEar;

    // Adjust true position of planet by true position of Earth.
    ptPla = space[i]; objPla = planet[i]; altPla = planetalt[i];
    SphToRec(r4 + r6, Mod(r1 + is.rSid + r3), r2 + r5,
      &space[i].x, &space[i].y, &space[i].z);
    PtAdd2(space[i], space[oEar]);
    PtAdd2(space[i], vEar);
    ProcessPlanet(i, is.rSid);
    ret[i] = (planet[i] - objPla);
    retalt[i] = (planetalt[i] - altPla);
    retlen[i] = (PtLen(space[i]) - PtLen(ptPla));
    space[i] = ptPla; planet[i] = objPla; planetalt[i] = altPla;

    if (!us.fTruePos) {
      // Convert AU to speed of light in days.
      rT = PtLen(ptPla) * rDayInYear / rLYToAU;
      SphToRec(PtLen(ptPla) - retlen[i]*rT, Mod(planet[i] - ret[i]*rT),
        planetalt[i] - retalt[i]*rT, &space[i].x, &space[i].y, &space[i].z);
      ProcessPlanet(i, 0.0);
    }
  }
}


// Compute the positions of the planets at a certain time using the Swiss
// Ephemeris accurate formulas. This will supersede the Matrix routine values
// and is only called when the -b switch is in effect. Not all objects or
// modes are available using this, but some additional values such as Moon and
// Node velocities not available without -b are. (This is the main place in
// Astrolog which calls the Swiss Ephemeris functions.)

void ComputeEphem(real t)
{
  int objCentCalc, objOrbit, imax, i, j;
  real r1, r2, r3, r4, r5, r6, dist1 = 0.0, dist2 = 0.0;
  flag fJPLPla, fJPL, fRet;
#ifdef SWISS
  EPHQUERY eq, eqGeo;
  flag fGeoAny = fFalse;
#endif
  EPHGEOROWS egr;

  ClearB((pbyte)&egr, sizeof(EPHGEOROWS));

  // Can compute the positions of Sun through Pluto, Chiron, the four
  // asteroids, Lilith, North Node, and Uranians using ephemeris files.

  // Whether the source answers in the Earth's frame with no light-time
  // correction, so this function has to re-center the rows itself. It
  // asked "is the chain's head horizons" five times over; the capability
  // is one question with one answer (EPHCAPS fGeoUncorrected).
  fJPLPla = FEphGeoUncorrected();
  objCentCalc = us.objCenter;
  if (objCentCalc > oNorm || FNodal(objCentCalc) ||
    (fJPLPla && us.objCenter > oSun) ||
    FJPL(FCust(objCentCalc) && rgTypSwiss[objCentCalc - custLo] == 4))
    objCentCalc = oSun;

  imax = Min(oNorm, is.nObj); imax = Max(imax, oSun);
#ifdef SWISS
  // The Swiss-family source of the registry asks the same way: one
  // query per cast, submitted once down the chain today's settings
  // derive (EPHEMERIS_PLUGINS_PLAN.md 4.1), before the loop reads. The
  // query holds exactly the objects the loop's Swiss branch will read:
  // not a Horizons object's fJPL, and not a slot-5 custom, which stays
  // ephemeris-less; each carries the objOrbit the inline call below
  // used to compute. One FSwissPlanet() call per object in the same
  // order, through FSubmitSwissLocal()'s delegation, so the calls --
  // and their bytes -- are the ones this branch has always made.
  // Every source, including the server: phase 6 made it a registered
  // source over a transport, so the chain walk reaches it like any other
  // and this function no longer knows it exists. It used to -- an
  // "#ifdef QT" branch prefetched the whole cast from the adapter and a
  // second one read each object back from it, bypassing the registry
  // entirely -- which is why a remote cast and a local one could drift.
  {
    {
      EphQueryInit(&eq, JulianDayFromTime(t));
      EphQueryInit(&eqGeo, JulianDayFromTime(t));
      for (i = oEar; i <= imax; i++) {
        if (FSkipEphem(i, objCentCalc, fJPLPla))
          continue;
        if (FCust(i) && rgTypSwiss[i - custLo] == 5)
          continue;
        objOrbit = us.fMoonMove ? ObjOrbit(i) : -1;
        if (objOrbit < 0 || objOrbit == oSun)
          objOrbit = objCentCalc;
        // Two queries, because the two sets must not share a chain.
        // The geocentric-uncorrected objects go down a chain of exactly
        // their own source; putting that source in the CAST's chain
        // would make it a fallback for every other object as well, and a
        // Swiss row that failed would quietly become a network fetch.
        // The selection did not ask for that and the program never did
        // it. The other direction matters too: these objects must not
        // fall back to Swiss, because the frame they come back in is the
        // whole reason the emulation below exists.
        if (FObjGeoSrc(i, fJPLPla, fFalse))
          FEphQueryAdd(&eqGeo, i, 0, objOrbit, NULL);
        else
          FEphQueryAdd(&eq, i, 0, objOrbit, NULL);
      }
      // The geocentric-uncorrected half, through its own source alone.
      // This is where the JPL Horizons fetch happens now: ComputeEphem()
      // used to call GetJPLHorizons() inline, per object, from the read
      // loop below -- the last place in the program that reached an
      // ephemeris without going through the registry.
      if (eqGeo.cobj > 0) {
        int isrcGeo = IEphSrcGeoUncorrected();
        if (isrcGeo != ephSrcNone)
          fGeoAny = FEphSubmitChain(&eqGeo, &isrcGeo, 1);
      }
      // What went unanswered, or came from another source than the one
      // selected because that one did not open, is said there.
      FEphSubmit(&eq);
      EphNoticeCast(&eq, fGeoAny);
    }
  }
#endif
  for (i = oEar; i <= imax; i++) {
    if (FSkipEphem(i, objCentCalc, fJPLPla))
      continue;

    // Read the row, from whichever of the two queries asked for it.
    // Every ephemeris this function uses now arrives through the
    // registry; there is no source it reaches for by name.
    fRet = fFalse;
    fJPL = FObjGeoSrc(i, fJPLPla, fFalse);
    if (fJPL) {
      fRet = FEphRead(&eqGeo, i, &r1, &r2, &r3, &r4, &r5, &r6);
    } else
    {
#ifdef SWISS
      if (FCust(i) && rgTypSwiss[i - custLo] == 5)
        fRet = fTrue;
      else
        // The query above already computed this object: read the row.
        // Same instant, same objOrbit, one FSwissPlanet() call, the
        // same six reals -- in FSwissPlanet()'s own argument order.
        fRet = FEphRead(&eq, i, &r1, &r2, &r3, &r4, &r5, &r6);
#endif
    }
    if (!fRet)
      continue;

    // Store positions and velocities in object array.
    planet[i]    = Mod(r1 + is.rSid);
    planetalt[i] = r2;
    ret[i]       = r3;
    retalt[i]    = r5;
    retlen[i]    = r6;

    // Compute x,y,z coordinates from azimuth, altitude, and distance.
    SphToRec(r4, planet[i], planetalt[i],
      &space[i].x, &space[i].y, &space[i].z);

    // The source answered in the Earth's frame, uncorrected: keep the row
    // as it gave it, and let the emulation below re-center the whole set
    // at once. Nothing cross-object happens inside this loop any more.
    if (fJPL) {
      egr.rgf[i] = fTrue;
      egr.rgr[i][0] = r1; egr.rgr[i][1] = r2; egr.rgr[i][2] = r3;
      egr.rgr[i][3] = r4; egr.rgr[i][4] = r5; egr.rgr[i][5] = r6;
    }
  } // i

  // JPL Horizons always generated geocentric, so make heliocentric.
  EphEmulateGeoRows(&egr, objCentCalc, imax);

  // If Sun is solar system barycenter, offset it by Earth's position.
  if (us.fBarycenter && !fJPLPla && objCentCalc == oEar) {
    PtNeg2(space[oSun], space[oEar]);
    ProcessPlanet(oSun, 0.0);
  }

  // The central object should be opposite the Sun (or the Earth).
  if (!FNodal(us.objCenter)) {
    i = (objCentCalc != oSun ? oSun : oEar);
    PtNeg2(space[objCentCalc], space[i]);
  }
  if (fJPLPla && us.objCenter > oSun)
    PtZero(space[oSun]);

  // South Node object is geocentrically opposite the North Node.
  if (!ignore[oSou]) {
    PtNeg2(space[oSou], space[oNod]);
    planet[oSou] = Mod(planet[oNod] + rDegHalf);
    ret[oSou] = ret[oNod];
  }

  // Nodes and Lilith are always generated geocentric, so make heliocentric.
  if (objCentCalc != oEar)
    for (i = oNod; i <= oLil; i++) if (!ignore[i]) {
      PtAdd2(space[i], space[oEar]);
      if (us.objCenter > oSun && !FNodal(us.objCenter)) {
        PtSub2(space[i], space[oSun]);
      }
      ProcessPlanet(i, is.rSid);
      ret[i] = ret[oEar];
    }

  // If other planet centered, shift all positions by central planet.
  if (us.objCenter > oSun) {
    for (i = 0; i <= is.nObj; i++) {
      // Don't shift if object restricted, or if it's central object.
      if ((ignore[i] && i != oSun) || i == us.objCenter || !FThing(i))
        continue;
      fJPL = FObjGeoSrc(i, fJPLPla, fTrue);
      // Don't shift if Swiss Ephemeris already shifted for us.
      if (!fJPL && !FNodal(i) && !FNodal(us.objCenter) &&
        us.objCenter <= oNorm && us.objCenter == objCentCalc)
        continue;
      if (fJPL && !fJPLPla && us.objCenter == objCentCalc)
        continue;
      if (us.fStarMagDist && FStar(i))
        dist1 = PtLen(space[i]);
      PtSub2(space[i], space[us.objCenter]);
      if (us.fStarMagDist && FStar(i)) {
        dist2 = us.fStarMagAbs ? 10.0 * rPCToAU : PtLen(space[i]);
        rStarBright[i-oNorm] = rStarBrightDef[i-oNorm] != rStarNot ?
          RStarBright(rStarBrightDef[i-oNorm], dist1, dist2) : rStarNot;
        kObjA[i] = KStarA(rStarBright[i-oNorm]);
      }
      ProcessPlanet(i, us.fSidereal ? is.rSid : 0.0);
    }
  }
  PtZero(space[us.objCenter]);

  // Potentially relocate objects so they orbit the central planet.
  if (us.fMoonMove)
    for (i = oMoo; i <= oNorm; i++) {
      if (ignore[i])
        continue;
      // Don't relocate if Swiss Ephemeris already relocated earlier.
      fJPL = FObjGeoSrc(i, fJPLPla, fTrue);
      if (us.objCenter <= oNorm && !fJPL)
        continue;
      // Don't relocate if object already orbits Sun or central planet.
      j = ObjOrbit(i);
      if (j < 0 || j == us.objCenter || (j == oSun && us.objCenter <= oNorm))
        continue;
      PtSub2(space[i], space[j]);
      ProcessPlanet(i, us.objCenter > oSun && us.fSidereal ? is.rSid : 0.0);
    }

  // Potentially adjust velocities relative to average rate of body's motion.
  if (us.fVelocity) {
    objCentCalc = ObjOrbit(us.objCenter);
    for (i = 0; i <= oNorm; i++) {
      if (!FThing(i) || ignore[i])
        continue;
      j = i;
      objOrbit = ObjOrbit(j);
      // Planets closer to the Sun average orbit at the speed of the Sun.
      if (objOrbit == objCentCalc && FNorm(j) && FNorm(us.objCenter)) {
        if (rObjDist[j] < rObjDist[us.objCenter])
          j = objOrbit;
      // Planetary moons average orbit at the speed of their planet.
      } else if (objOrbit >= 0 && objOrbit != oSun &&
        objOrbit != us.objCenter)
        j = objOrbit;
      // Planets orbited by moons average orbit at the speed of the moon.
      if (objCentCalc >= 0 && objCentCalc != oSun && j == objCentCalc)
        j = us.objCenter;
      // The Sun moves at the speed of the central object orbiting the Sun.
      if (j == oSun)
        j = (us.objCenter == oSun ? oEar : us.objCenter);
      ret[i] /= (rDegMax / (rObjYear[j] * rDayInYear));
    }
  }
}
#endif


// Subprocedures of CastChart(). Each is one self-contained phase of the chart
// cast, extracted from the 400-line CastChart() body. They read and write the
// same globals (planet[], chouse[], is.*, us.*, cp0) that CastChart() does;
// they are called inside CastChart()'s cooked-ciCore window, after positions
// are computed and before the final sort and house assignment.


// Return the direction arc, in degrees, for a progressed chart directed with
// -pa or -pv, and in *pjd the Julian day of the chart it is measured from.
// Naibod's rate is the Sun's mean motion, 360/365.24219 degrees for each
// progressed day (-pd real days). Otherwise it is the true arc of the -pO
// object between that chart's moment and its progressed moment at the -pd
// rate, in longitude, or in right ascension with each moment's own true
// obliquity; "-pO -1" is one degree per progressed day. A converse chart is
// directed by the forward arc, subtracted.

static real RProgArc(real *pjd)
{
  real jd, rDays, r;
#ifdef SWISS
  real lon1, lat1, lon2, lat2, rT;
  EPHQUERY eqp;
#endif

  jd = JulianDayFromTime(us.nProgress == ptSolarArc ? is.T : is.Tp);
  rDays = (is.JDp - jd - 0.5) / us.rProgDay;
  *pjd = jd;
  if (FProgArcNaibod(us.nProgArc))
    r = rDays * rDegMax / rDayInYear;
#ifdef SWISS
  else if (us.objProgArc >= 0) {
    // The side call goes through the registry, as an instant list of
    // the two instants this arc needs (section 4.1). One query per
    // instant this phase; FSwissPlanet() runs inside the source's
    // submit, so the calls -- and their bytes -- are the ones this
    // branch has always made.
    EphQueryInit(&eqp, jd);
    FEphQueryAdd(&eqp, us.objProgArc, 0, us.objCenter, NULL);
    FEphSubmitSide(&eqp);
    FEphRead(&eqp, us.objProgArc, &lon1, &lat1, &rT, &rT, &rT, &rT);
    EphQueryInit(&eqp, jd + rDays);
    FEphQueryAdd(&eqp, us.objProgArc, 0, us.objCenter, NULL);
    FEphSubmitSide(&eqp);
    FEphRead(&eqp, us.objProgArc, &lon2, &lat2, &rT, &rT, &rT, &rT);
    if (FProgArcRA(us.nProgArc)) {
      CoorXform(&lon1, &lat1, RObliquityTrue(jd));
      CoorXform(&lon2, &lat2, RObliquityTrue(jd + rDays));
    }
    r = MinDifference(lon1, lon2);
  }
#endif
  else
    r = rDays;
  return us.fProgConverse ? -r : r;
}


#ifdef SWISS
// Direct a point by an arc in right ascension, keeping its ecliptic
// latitude: return the tropical longitude, at the same latitude, whose right
// ascension is the point's own plus the arc. With x = cos(e) cos(a) and
// y = sin(a), the ecliptic point with right ascension a lies at longitude
// atan2(y, x); a latitude b moves it by asin(tan(b) sin(e) cos(a) / |x,y|),
// which solves cos(b) (sin(L) cos(e) cos(a) - cos(L) sin(a)) = sin(b) sin(e)
// cos(a) on the branch that reduces to atan2(y, x) at b = 0.

static real RDirectRA(real lon, real lat, real arc, real obl)
{
  real ra = lon, dec = lat, e, a, x, y, s;

  CoorXform(&ra, &dec, obl);
  e = RFromD(obl);
  a = RFromD(Mod(ra + arc));
  x = RCos(e) * RCos(a);
  y = RSin(a);
  s = RTan(RFromD(lat)) * RSin(e) * RCos(a) / RSqr(x*x + y*y);
  s = Max(-1.0, Min(1.0, s));
  return Mod(DFromR(RAngle(x, y) + RAsin(s)));
}


// Apply a direction arc in right ascension (-pa 1 or 3). For a solar arc
// chart each planet is moved to the longitude at its own ecliptic latitude
// whose right ascension is its natal one plus the arc. The angles and cusps
// are cast from the natal RAMC plus the arc, at the birth latitude, the way
// =pc casts them from a directed MC; the Part of Fortune moves with them as
// it does in longitude. Everything uses the natal chart's true obliquity.

static void ApplyProgArcRA(real r)
{
  real t = us.nProgress == ptSolarArc ? is.T : is.Tp, obl, armc,
    asc, mc, vtx, ep, rT;
  int i, k;

  obl = RObliquityTrue(JulianDayFromTime(t));
  if (us.nProgress == ptSolarArc) {
    for (i = 0; i <= is.nObj; i++) {
      if (i == oFor)
        i = cuspHi+1;    // Skip over house cusp objects handled below.
      planet[i] = Untropical(RDirectRA(Tropical(planet[i]), planetalt[i],
        r, obl));
    }
  }
  r /= us.rProgCusp;
  planet[oFor] = Untropical(RDirectRA(Tropical(planet[oFor]),
    planetalt[oFor], r, obl));
  // is.RA carries the offset SwissHouse() adds to everything it returns.
  armc = is.RA - (us.fSidereal ? is.rSid - is.rNut : is.rSid) + r;
  k = us.fGeodetic; us.fGeodetic = fTrue;
  SwissHouse(t, rDegMax - Mod(armc), AA, us.nHouseSystem,
    &asc, &mc, &rT, &vtx, &ep, &rT, &rT, &rT);
  us.fGeodetic = k;
  planet[oVtx] = vtx; planet[oEP] = ep;
  for (i = 1; i <= cSign; i++)
    planet[cuspLo-1 + i] = chouse[i];
  if (!us.fHouseAngle) {
    planet[oAsc] = asc; planet[oMC] = mc;
    planet[oDes] = Mod(asc + rDegHalf);
    planet[oNad] = Mod(mc + rDegHalf);
  }
}
#endif


// Apply solar arc or mixed progression offsets to planet and house positions.
// This is the block that was inline in CastChart() under
// "if (us.fProgress && us.nProgress != ptCast)".

static void ComputeChartProgressions()
{
  real r, r2;
  int i, k;

  // A direction in right ascension, by Naibod's rate, or converse, has its
  // own arc. The original arc below is kept exactly as it was.
  if (us.nProgArc != paLong || us.fProgConverse) {
    r = RProgArc(&r2);
  } else
  // Compute true arc based on planet movement, or a fixed rate offset.
#ifdef SWISS
  if (us.objProgArc >= 0) {
    EPHQUERY eqp;
    EphQueryInit(&eqp, JulianDayFromTime(is.Tp));
    FEphQueryAdd(&eqp, us.objProgArc, 0, us.objCenter, NULL);
    FEphSubmitSide(&eqp);
    FEphRead(&eqp, us.objProgArc, &r, &r2, &r2, &r2, &r2, &r2);
    r = Mod(r + is.rSid);
    r2 = (us.nProgress == ptSolarArc ? MinDifference(planet[us.objProgArc],
      r) : MinDifference(r, planet[us.objProgArc]));
    r = r2 / (us.rProgDay / rDayInYear);
  } else
#endif
  {
    r2 = JulianDayFromTime(us.nProgress == ptSolarArc ? is.T : is.Tp);
    r = (is.JDp - r2 - 0.5) / us.rProgDay;
  }
#ifdef EXPRESS
  // Adjust progression arc with AstroExpression.
  if (!us.fExpOff && FSzSet(us.szExpProg0)) {
    ExpSetR(iLetterX, is.JDp);
    ExpSetR(iLetterY, r2);
    ExpSetR(iLetterZ, r);
    ParseExpression(us.szExpProg0);
    r = RExpGet(iLetterZ);
  }
#endif
#ifdef SWISS
  if (FProgArcRA(us.nProgArc)) {
    ApplyProgArcRA(r);
    return;
  }
#endif
  // Full solar arc progressions apply offset to all planets.
  if (us.nProgress == ptSolarArc) {
    for (i = 0; i <= is.nObj; i++) {
      if (i == oFor)
        i = cuspHi+1;    // Skip over house cusp objects handled below.
      planet[i] = Mod(planet[i] + r);
    }
  }
  // Mixed solar arc progressions only apply offset to house cusps.
  r /= us.rProgCusp;
  for (i = oFor; i <= cuspHi; i++)
    planet[i] = Mod(planet[i] + r);
  for (i = 1; i <= cSign; i++)
    chouse[i] = Mod(chouse[i] + r);
#ifdef SWISS
  // May want to recalculate cusps based on the new position of the MC.
  if (us.fProgRAMC) {
    k = us.fGeodetic; us.fGeodetic = fTrue;
    r = Tropical(planet[oMC]); r2 = 0.0;
    // With the TRUE obliquity, which is what SwissHouse() casts the houses
    // with. is.OB is the mean one (SwissHouse's "*ob = eps"), and converting
    // with it put the recalculated MC 0.37" of arc short of the directed MC
    // it was derived from, for the chart of 19 Nov 1971 progressed to 2026.
    CoorXform(&r, &r2, RObliquityTrue(JulianDayFromTime(
      us.nProgress == ptSolarArc ? is.T : is.Tp)));
    r = Untropical(r);
    SwissHouse(us.nProgress == ptSolarArc ? is.T : is.Tp,
      rDegMax - r, AA, us.nHouseSystem, &r, &r, &r, &r, &r, &r, &r, &r);
    us.fGeodetic = k;
    for (i = 1; i <= cSign; i++)
      planet[cuspLo-1 + i] = chouse[i];
  }
#endif
}


// If -x harmonic chart in effect, then multiply all planet positions.

static void ApplyHarmonicChart()
{
  int i;

  if (us.rHarmonic != 1.0)
    for (i = 0; i <= is.nObj; i++)
      planet[i] = Mod(planet[i] * us.rHarmonic);
}


// If -Y1 chart rotation in effect, then rotate the planets accordingly.

static void ApplyChartRotation()
{
  real r;
  int i, k;

  if (us.objRot1 != us.objRot2 || us.fObjRotWhole) {
    r = planet[us.objRot2];
    if (us.fObjRotWhole)
      r = (real)((SFromZ(r)-1)*30);
    r -= planet[us.objRot1];
    k = Max(is.nObj, o12h);
    for (i = 0; i <= k; i++)
      planet[i] = Mod(planet[i] + r);
  }
}


// Check to see if are -F forcing any objects to be particular values.

static void ApplyForcedObjects()
{
  int i, k, k2;

  for (i = 0; i <= is.nObj; i++)
    if (!FForceNone(force[i])) {
      if (FForcePos(force[i])) {
        // Force to a specific zodiac position.
        planet[i] = RForcePos(force[i]);
        planetalt[i] = ret[i] = retalt[i] = retlen[i] = 0.0;
      } else {
        // Force to a midpoint of two other positions.
        k = ObjForceMid1(force[i]); k2 = ObjForceMid2(force[i]);
        planet[i] = Midpoint(planet[k], planet[k2]);
        planetalt[i] = (planetalt[k] + planetalt[k2]) / 2.0;
        ret[i] = (ret[k] + ret[k2]) / 2.0;
        retalt[i] = (retalt[k] + retalt[k2]) / 2.0;
        retlen[i] = (retlen[k] + retlen[k2]) / 2.0;
      }
    }
}


// If -1 or -2 solar chart in effect, then rotate the houses accordingly.

static void ApplySolarChartHouses()
{
  real r;
  int i;

  if (us.objOnAsc) {
    r = planet[NAbs(us.objOnAsc)-1];
    if (us.fSolarWhole)
      r = ZFromS(SFromZ(r));
    r -= (us.objOnAsc > 0 ? is.Asc : is.MC);
    for (i = 1; i <= cSign; i++)
      chouse[i] = Mod(chouse[i] + r + rSmall);
  }
}


// If -f domal chart switch in effect, switch planet and house positions.

static void ApplyDomalFlip()
{
  real housetemp[cSign+1];
  int i, k;

  if (us.fFlip) {
    ComputeInHouses();
    for (i = 0; i <= is.nObj; i++) {
      k = inhouse[i];
      inhouse[i] = SFromZ(planet[i]);
      planet[i] = ZFromS(k)+MinDistance(chouse[k], planet[i]) /
        MinDistance(chouse[k], chouse[Mod12(k+1)])*30.0;
    }
    for (i = 1; i <= cSign; i++) {
      k = NHousePlaceIn2D(ZFromS(i));
      housetemp[i] = ZFromS(k)+MinDistance(chouse[k], ZFromS(i)) /
        MinDistance(chouse[k], chouse[Mod12(k+1)])*30.0;
    }
    for (i = 1; i <= cSign; i++)
      chouse[i] = housetemp[i];
  }
}


// If -3 decan, -4 dwad, or -9 navamsa chart switch in effect, edit planet
// positions accordingly.

static void ApplyDecanDwadNavamsa()
{
  int i, k;

  if (us.fDecan)
    for (i = 0; i <= is.nObj; i++)
      planet[i] = Decan(planet[i]);

  if (us.nDwad > 0)
    for (k = 0; k < us.nDwad; k++)
      for (i = 0; i <= is.nObj; i++)
        planet[i] = Dwad(planet[i]);

  if (us.fNavamsa)
    for (i = 0; i <= is.nObj; i++)
      planet[i] = Navamsa(planet[i]);
}


// This is probably the main routine in all of Astrolog. It generates a chart,
// calculating the positions of all the celestial bodies and house cusps,
// based on the current chart information, and saves them for use by any of
// the display routines.

real CastChart(int nContext)
{
  real r;
  int i, k;

  is.nContext = nContext;
#ifdef EXPRESS
  // Notify AstroExpression a chart is about to be cast.
  if (!us.fExpOff && FSzSet(us.szExpCast1))
    ParseExpression(us.szExpCast1);
#endif

  // If month is negative, then chart was read in through a -o0 position file,
  // so planet positions are already in the arrays.

  if (FNoTimeOrSpace(ciCore)) {
    is.MC = planet[oMC]; is.Asc = planet[oAsc];
    ComputeInHouses();
    return 0.0;
  }

  // Time zone 24 means to have the time of day be in Local Mean Time (LMT).
  // This is done by making the time zone value reflect the logical offset
  // from UTC as indicated by the chart's longitude value.

  // From here to the end of the function, ciCore holds COOKED values, not
  // what the user typed: an LMT/LAT zone is resolved from the longitude,
  // an automatic Daylight setting from is.fDst, the zone is folded into
  // the time (making it UT), and the latitude is clamped off the exact
  // poles. Readers that depend on the cooked state: the is.T derivation
  // below, ComputeVariables()'s TT, the house math's AA, and any
  // AstroExpression hook that fires during the cast (funTim/funDst/
  // funZon/funLat read these fields). The Borrow restores the typed
  // values at every exit from the function; TestCastCookingQt() pins
  // both the cooked interpretation and the restore.
  Borrow bciCore(ciCore);
  is.JD = (real)MdyToJulian(MM, DD, YY);
  if (ZZ == zonLMT)
    ZZ = OO / 15.0;
  else if (ZZ == zonLAT)
    ZZ = OO / 15.0 - SwissLatLmt(is.JD);

  // Resolve a progression target date against this chart: its zone, with
  // Daylight Saving as the time zone rules of its location have it ON THE
  // TARGET DATE. Before this the target took the default zone and Daylight
  // setting, so with the Daylight field fixed on, a winter target was an
  // hour off. Where no rules answer -- no atlas, or the location's zone on
  // that date isn't the chart's -- the chart's own Daylight setting is
  // kept. Only a target that SetProgressTarget() set is touched: anything
  // else that has put a moment into is.JDp since is left alone.
  if (us.fProgress && is.JDp == is.JDpTarget && FValidMon(is.ciProg.mon)) {
    real dstProg = DstReal(SS);
#ifdef ATLAS
    FDstForLocation(OO, AA, is.ciProg.mon, is.ciProg.day, is.ciProg.yea,
      is.ciProg.tim, ZZ, &dstProg);
#endif
    is.ciProg.dst = dstProg; is.ciProg.zon = ZZ;
    is.JDp = is.JDpTarget = MdytszToJulian(is.ciProg.mon, is.ciProg.day,
      is.ciProg.yea, is.ciProg.tim, dstProg, ZZ);
  }
  if (SS == dstAuto)
    SS = (real)is.fDst;
  TT = RSgn(TT)*RFloor(RAbs(TT))+RFract(RAbs(TT)) + (ZZ - SS);
  AA = Min(AA, rDegQuad-rSmall);     // Make sure chart isn't being cast on
  AA = Max(AA, -(rDegQuad-rSmall));  // precise North or South Pole.

  ClearB((pbyte)&cp0, sizeof(CP));     // On ecliptic unless say otherwise.
  ClearB((pbyte)space, sizeof(space));

  is.T = (is.JD + TT/24.0) + (us.rCuspAddition/24.0);
  if (us.fProgress) {

    // For ptCast, is.Tp is time that progressed chart cusps cast for.
    // For ptMixed, is.Tp is base chart time to solar arc cusps from.
    // A converse chart (-pv) is cast as far BEFORE birth as a forward one
    // is after it. A solar arc chart's own moment stays forward, since a
    // converse direction subtracts the forward arc.
    is.Tp = is.T;
    if (us.nProgress != ptMixed)
      is.Tp += (us.fProgConverse && us.nProgress == ptCast ? -1.0 : 1.0) *
        (is.JDp - is.Tp) / ((us.nProgress != ptSolarArc ||
        us.objProgArc < 0) ? (us.rProgDay * us.rProgCusp) : rDayInYear);
    is.Tp = (is.Tp - 2415020.5) / 36525.0;

    // Determine actual time that a progressed chart is to be cast for.
    if (us.nProgress != ptSolarArc) {
      is.T += (us.fProgConverse ? -1.0 : 1.0) * ((is.JDp - is.T) /
        us.rProgDay);
#ifdef EXPRESS
      // Adjust progression times with AstroExpressions.
      if (!us.fExpOff && FSzSet(us.szExpProg)) {
        ExpSetR(iLetterX, is.JDp);
        ExpSetR(iLetterY, is.Tp);
        ExpSetR(iLetterZ, is.T);
        ParseExpression(us.szExpProg);
        is.Tp = RExpGet(iLetterY);
        is.T  = RExpGet(iLetterZ);
      }
#endif
    }
  }
  is.T -= ((us.rCuspAddition - us.rObjAddition) / 24.0);
  is.T = (is.T - 2415020.5) / 36525.0;

  // Go calculate house cusp and angle positions.

#ifdef SWISS
  if (FEphSpeeds()) {
    SwissHouse(us.fProgress && us.nProgress != ptSolarArc ? is.Tp : is.T,
      OO, AA, us.nHouseSystem,
      &is.Asc, &is.MC, &is.RA, &is.Vtx, &is.EP, &is.OB, &is.rOff, &is.rNut);
  } else
#endif
  {
#ifdef MATRIX
    is.rOff = ProcessInput();
    ComputeVariables(&is.Vtx);
    if (us.fGeodetic)                // Check for -G geodetic chart.
      is.RA = Mod(-OO);
    is.MC  = CuspMidheaven();        // Calculate Ascendant & Midheaven.
    is.Asc = CuspAscendant();
    is.EP  = CuspEastPoint();
    ComputeHouses(us.nHouseSystem);  // Go calculate house cusps.
#endif
  }
  // This value (often same as is.RA) is frequently used, so compute once.
  cp0.lonMC = Tropical(is.MC); r = 0.0;
  EclToEqu(&cp0.lonMC, &r);

#ifdef MATRIX
  // Go calculate planet, Moon, and North Node positions.

  // The Matrix source's half of the legacy cast (None casts nothing):
  // ComputePlanets() runs under a Matrix primary and no other.
  if (FSrcChainHead("matrix")) {
    ComputePlanets();
    if (!ignore[oMoo] || !ignore[oNod] || !ignore[oSou] || !ignore[oFor]) {
      ComputeLunar(&planet[oMoo], &planetalt[oMoo],
        &planet[oNod], &planetalt[oNod]);
      ret[oNod] = -1.0;
    }
  }
#endif

  // Go calculate star positions if -U switch in effect.

  if (us.fStar || FStar(us.objCenter))
    ComputeStars(is.T, (us.fSidereal ? us.rZodiacOffset : -is.rOff) +
      us.rZodiacOffsetAll);

#ifdef EPHEM
  // Compute more accurate ephemeris positions for certain objects.
  // The legacy-cast sources -- Matrix and None -- are exactly the ones
  // the old files switch ruled out.

  if (FEphSpeeds())
    ComputeEphem(is.T);
#endif

  // Certain objects are positioned directly opposite to other objects.

  i = (us.objCenter != oSun ? oSun : oEar);
  planet[us.objCenter] = Mod(planet[i] + rDegHalf);
  planetalt[us.objCenter] = -planetalt[i];
  ret[us.objCenter] = ret[i];
  retalt[us.objCenter] = -retalt[i];
  if (!FEphSpeeds()) {
    planet[oSou] = Mod(planet[oNod] + rDegHalf);
    if (!us.fVelocity) {
      ret[oNod] = ret[oSou] = -0.053;
      ret[oMoo] = 12.2;
    } else
      ret[oNod] = ret[oSou] = ret[oMoo] = 1.0;
  }

  // Fill in "planet" positions corresponding to house cusps.

  planet[oVtx] = is.Vtx; planet[oEP] = is.EP;
  for (i = 1; i <= cSign; i++)
    planet[cuspLo-1 + i] = chouse[i];
  if (!us.fHouseAngle) {
    planet[oAsc] = is.Asc; planet[oMC] = is.MC;
    planet[oDes] = Mod(is.Asc + rDegHalf);
    planet[oNad] = Mod(is.MC + rDegHalf);
  }
  for (i = oVtx; i <= cuspHi; i++) {
    r = FEphSpeeds() ? ret[i] : (rDegMax + 1.0);
    if (us.fVelocity)
      r /= (rDegMax + 1.0);
    ret[i] = r;
  }

#ifdef ARABIC
  // Calculate position of Part of Fortune, and custom Arabic parts.

  if (!ignore[oFor]) {
    ComputeArabic(apFor, &planet[oFor], &planetalt[oFor], &ret[oFor],
      &r, &retalt[oFor], &retlen[oFor]);
    if (r != 0.0)
      SphToRec(r, planet[oFor], planetalt[oFor],
        &space[oFor].x, &space[oFor].y, &space[oFor].z);
  }
#ifdef SWISS
  for (i = custLo; i <= custHi; i++) {
    if (!ignore[i] && rgTypSwiss[i-custLo] == 5) {
      ComputeArabic(rgObjSwiss[i-custLo] - 1, &planet[i], &planetalt[i],
        &ret[i], &r, &retalt[i], &retlen[i]);
      if (r != 0.0)
        SphToRec(r, planet[i], planetalt[i],
          &space[i].x, &space[i].y, &space[i].z);
      else
        space[i].x = space[i].y = space[i].z = 0.0;
    }
  }
#endif
#endif // ARABIC

  // Transform ecliptic to equatorial coordinates if -sr in effect.

  if (us.fEquator || us.fEquator2)
    for (i = 0; i <= is.nObj; i++) if (!ignore[i]) {
      r = Tropical(planet[i]);
      EclToEquDir(&r, &planetalt[i], &ret[i], &retalt[i],
        us.fEquator, us.fEquator2, fTrue);
      planet[i] = Untropical(r);
    }

  // Now, may have to modify the base positions calculated above based on what
  // type of chart is being generated.

  if (us.fProgress && us.nProgress != ptCast)
    ComputeChartProgressions();
  ApplyHarmonicChart();
  ApplyChartRotation();
  ApplyForcedObjects();
  ApplySolarChartHouses();
  ApplyDomalFlip();
  ApplyDecanDwadNavamsa();

  // Sort planet and star positions now that all positions are finalized.

  for (i = 0; i <= is.nObj; i++)
    if (!ignore[i])
      cp0.dist[i] = PtLen(cp0.pt[i]);
  SortPlanets();

#ifdef EXPRESS
  // Adjust final planet and house positions with AstroExpressions.

  if (!us.fExpOff) {
    if (FSzSet(us.szExpObj)) {
      k = Max(is.nObj, o12h);
      for (i = 0; i <= k; i++) if (!ignore[i] || FCusp(i)) {
        ExpSetN(iLetterV, i);
        ExpSetR(iLetterW, planet[i]);
        ExpSetR(iLetterX, planetalt[i]);
        ExpSetR(iLetterY, ret[i]);
        ExpSetR(iLetterZ, retalt[i]);
        ParseExpression(us.szExpObj);
        planet[i]    = Mod(RExpGet(iLetterW));
        planetalt[i] = RExpGet(iLetterX);
        planetalt[i] = Min(planetalt[i], rDegQuad);
        planetalt[i] = Max(planetalt[i], -rDegQuad);
        ret[i]       = RExpGet(iLetterY);
        retalt[i]    = RExpGet(iLetterZ);
      }
    }
    if (FSzSet(us.szExpHou))
      for (i = 1; i <= cSign; i++) {
        ExpSetN(iLetterX, i);
        ExpSetR(iLetterY, chouse[i]);
        ExpSetR(iLetterZ, chouse3[i]);
        ParseExpression(us.szExpHou);
        chouse[i]  = Mod(RExpGet(iLetterY));
        chouse3[i] = Mod(RExpGet(iLetterZ));
      }
  }
#endif

  ComputeInHouses();    // Figure out what house everything falls in.
#ifdef EXPRESS
  // Notify AstroExpression a chart has just been cast.
  if (!us.fExpOff && FSzSet(us.szExpCast2))
    ParseExpression(us.szExpCast2);
#endif
  return is.T;
}


// Calculate the position of each planet with respect to the Gauquelin
// sectors. This is used by the sector charts. Fill out the planet position
// array where one degree means 1/10 the way across one of the 36 sectors.

void CastSectors()
{
  int source[MAXINDAY], type[MAXINDAY], occurcount, division, div,
    i, j, s1, s2, iSav, fSav;
  real time[MAXINDAY], rgalt1[objMax], rgalt2[objMax],
    azi1, azi2, alt1, alt2, mc1, mc2, d, k;
  CP cpA, cpB;

  // If the -l0 approximate sectors flag is set, we can quickly get rough
  // positions by having each position be the location of the planet as mapped
  // into Placidus houses. The -f flip houses flag does this for us.

  if (us.fSectorApprox) {
    iSav = us.nHouseSystem; us.nHouseSystem = hsPlacidus;
    inv(us.fFlip);
    CastChart(0);
    inv(us.fFlip);
    us.nHouseSystem = iSav;
    return;
  }

  // If not approximating sectors, then they need to be computed the formal
  // way: based on a planet's nearest rising and setting times. The code below
  // is similar to ChartHorizonRising() accessed by the -Zd switch.

  fSav = us.fSidereal; us.fSidereal = fFalse;
  division = us.nDivision * 4;
  occurcount = 0;

  // Start scanning from 18 hours before to 18 hours after the time of the
  // chart in question, to find the closest rising and setting times.

  ciCore = ciMain; ciCore.tim -= 18.0;
  if (ciCore.tim < 0.0) {
    ciCore.tim += 24.0;
    ciCore.day--;
  }
  CastChart(0);
  mc2 = planet[oMC]; k = planetalt[oMC];
  EclToEqu(&mc2, &k);
  cpB = cp0;
  for (i = 0; i <= is.nObj; i++)
    rgalt2[i] = planetalt[i];

  // Loop through 36 hours, dividing it into a certain number of segments.
  // For each segment we get the planet positions at its endpoints.

  for (div = 1; div <= division; div++) {
    ciCore = ciMain;
    ciCore.tim = ciCore.tim - 18.0 + 36.0*(real)div/(real)division;
    if (ciCore.tim < 0.0) {
      ciCore.tim += 24.0;
      ciCore.day--;
    } else if (ciCore.tim >= 24.0) {
      ciCore.tim -= 24.0;
      ciCore.day++;
    }
    CastChart(-1);
    mc1 = mc2;
    mc2 = planet[oMC]; k = planetalt[oMC];
    EclToEqu(&mc2, &k);
    cpA = cpB; cpB = cp0;
    for (i = 0; i <= is.nObj; i++) {
      rgalt1[i] = rgalt2[i]; rgalt2[i] = planetalt[i];
    }

    // During our segment, check to see if each planet rises or sets.

    for (i = 0; i <= is.nObj; i++) if (!FIgnore(i)) {
      EclToHoriz(&azi1, &alt1, cpA.obj[i], rgalt1[i], mc1, Lat);
      EclToHoriz(&azi2, &alt2, cpB.obj[i], rgalt2[i], mc2, Lat);
      j = 0;
      if ((alt1 > 0.0) != (alt2 > 0.0)) {
        d = RAbs(alt1)/(RAbs(alt1)+RAbs(alt2));
        k = Mod(azi1 + d*MinDifference(azi1, azi2));
        j = 1 + (MinDistance(k, rDegHalf) < rDegQuad);
      }
      if (j && occurcount < MAXINDAY) {
        source[occurcount] = i;
        type[occurcount] = j;
        time[occurcount] = 36.0*((real)(div-1)+d)/(real)division*60.0;
        occurcount++;
      }
    }
  }

  // Sort each event in order of time when it happens during the day.

  for (i = 1; i < occurcount; i++) {
    j = i-1;
    while (j >= 0 && time[j] > time[j+1]) {
      SwapN(source[j], source[j+1]);
      SwapN(type[j], type[j+1]);
      SwapR(&time[j], &time[j+1]);
      j--;
    }
  }

  // Now fill out the planet array with the appropriate sector location.

  for (i = 0; i <= is.nObj; i++) if (!ignore[i]) {
    planet[i] = 0.0;
    // Search for the first rising or setting event of our planet.
    for (s2 = 0; s2 < occurcount && source[s2] != i; s2++)
      ;
    if (s2 == occurcount) {
      // If we failed to find a rising/setting bracket around our time,
      // automatically restrict that planet so it doesn't show up.
      ignore[i] = fTrue;
      continue;
    }
    // Search for a valid rising/setting bracket around the chart's time.
    {
    flag fFound = fFalse;
    for (;;) {
      // One rising or setting event was found. Now search for the next one.
      s1 = s2;
      for (s2 = s1 + 1; s2 < occurcount && source[s2] != i; s2++)
        ;
      if (s2 == occurcount)
        break;
      // Reject the two events if either (1) they're both the same, i.e. both
      // rising or both setting, or (2) they don't bracket the chart's time.
      if (type[s2] == type[s1] || time[s1] > 18.0*60.0 || time[s2] < 18.0*60.0)
        continue;
      // Cool, found the rising/setting bracket. The sector position is the
      // proportion the chart time is between the two event times.
      planet[i] = (18.0*60.0 - time[s1])/(time[s2] - time[s1])*rDegHalf;
      if (type[s1] == 2)
        planet[i] += rDegHalf;
      planet[i] = Mod(rDegMax - planet[i]);
      fFound = fTrue;
      break;
    }
    if (!fFound)
      ignore[i] = fTrue;
    }
  }

  // Restore original chart info since have overwritten it.

  ciCore = ciMain;
  us.fSidereal = fSav;
}


/*
******************************************************************************
** Aspect Calculations.
******************************************************************************
*/

// Set up the aspect/midpoint grid. Allocate memory for this array, if not
// already done. Allocation is only done once, first time this is called.

flag FEnsureGrid(void)
{
  if (grid != NULL)
    return fTrue;
  grid = (GridInfo *)PAllocate(sizeof(GridInfo), "grid");
  return grid != NULL;
}


// Indicate whether some aspect between two objects should be shown.

flag FAcceptAspect(int obj1, int asp, int obj2)
{
  int oCen;
  flag fSupp, fTrans;

  // Negative aspect means context is a transit to transit consideration.
  fTrans = (asp < 0);
  if (fTrans)
    neg(asp);

  // If the aspect restricted, reject immediately.
  if (FIgnoreA(asp))
    return fFalse;
  if (us.objRequire >= 0 && obj1 != us.objRequire && obj2 != us.objRequire)
    return fFalse;

  // Transits always need to prevent aspects involving continually opposite
  // objects, to prevent exact aspect events numerous times per day.
  oCen = us.objCenter == oSun ? oEar : us.objCenter;
  if (!us.fSmartCusp) {
    if (!fTrans)
      return fTrue;
    if (us.objCenter == oEar &&
      (obj1 == oNod || obj2 == oNod) && (obj1 == oSou || obj2 == oSou))
      return fFalse;
    if ((obj1 == oSun || obj2 == oSun) && (obj1 == oCen || obj2 == oCen))
      return fFalse;
    return fTrue;
  }

  // Allow only conjunctions to the minor house cusps.
  if ((FMinor(obj1) || FMinor(obj2)) && asp > aCon)
    return fFalse;

  // Is this a weaker aspect supplemental to a stronger one present?
  fSupp = (asp == aOpp && !FIgnoreA(aCon)) ||
    (asp == aSex && !FIgnoreA(aTri)) || (asp == aSSx && !FIgnoreA(aInc)) ||
    (asp == aSes && !FIgnoreA(aSSq)) || (asp == aSQn && !FIgnoreA(aBQn)) ||
    (asp == aDc3 && !FIgnoreA(aQui));

  // Prevent any simultaneous aspects to opposing Angle cusps, e.g. if
  // Conjunct one, don't be Opposite the other; if Trine one, don't Sextile
  // the other; don't Square both at once, etc.
  if (!ignore[oMC] && !ignore[oNad] &&
    (((obj1 == oMC || obj2 == oMC) && fSupp) ||
    ((obj1 == oNad || obj2 == oNad) && (fSupp || asp == aSqu))))
    return fFalse;
  if (!ignore[oAsc] && !ignore[oDes] &&
    (((obj1 == oAsc || obj2 == oAsc) && fSupp) ||
    ((obj1 == oDes || obj2 == oDes) && (fSupp || asp == aSqu))))
    return fFalse;

  // Prevent any simultaneous aspects to the North and South Node.
  if (us.objCenter == oEar && !ignore[oNod] && !ignore[oSou] &&
    (((obj1 == oNod || obj2 == oNod) && fSupp) ||
    ((obj1 == oSou || obj2 == oSou) && (fSupp || asp == aSqu))))
    return fFalse;

  // Prevent any simultaneous aspects to the Sun and central planet.
  if (!ignore[oCen] && !ignore[oSun] &&
    (((obj1 == oSun || obj2 == oSun) && fSupp) ||
    ((obj1 == oCen || obj2 == oCen) && (fSupp || asp == aSqu))))
    return fFalse;

  return fTrue;
}


// This is a subprocedure of FCreateGrid() and FCreateGridRelation(). Given
// two planets, determine what aspect, if any, is present between them, and
// determine the aspect's orb too.

int GetAspect(CONST GRDOBJR &planet1, CONST GRDOBJR &planet2,
  CONST GRDOBJR &planetalt1, CONST GRDOBJR &planetalt2,
  CONST GRDOBJR &ret1, CONST GRDOBJR &ret2, int i, int j, real *prOrb)
{
  int asp;
  real rAngle, rAngle3D = 0.0, rDiff, rOrb, ret1a;

  // Compute the angle between the two planets.
  rAngle = MinDistance(planet1[i], planet2[j]);
  if (us.fAspect3D || us.fAspectLat)
    rAngle3D = SphDistance(planet1[i], planetalt1[i],
      planet2[j], planetalt2[j]);

  // Check each aspect angle to see if it applies.
  for (asp = 1; asp <= us.nAsp; asp++) {
    if (!FAcceptAspect(i, asp, j))
      continue;
    rDiff = (!us.fAspect3D ? rAngle : rAngle3D) - rAspAngle[ASPT(asp)];
    rOrb = GetOrb(i, j, asp);

    // If -ga switch in effect, then change the sign of the orb to correspond
    // to whether the aspect is applying or separating. To do this, check the
    // velocity vectors to see if the planets are moving toward, away, or are
    // overtaking each other.

    if (us.nAppSep == 1) {
      ret1a = us.nRel > rcTransit ? ret1[i] : 0.0;
      rDiff *= RSgn2(ret2[j]-ret1a) * RSgn2(MinDifference(planet1[i],
        planet2[j]));
    } else if (us.nAppSep == 2) {
      // The -gx switch means make aspect orb signs reflect waxing/waning.
      ret1a = us.nRel > rcTransit ? ret1[i] : 0.0;
      rDiff = RAbs(rDiff) * RSgn2(ret1a-ret2[j]) *
        RSgn2(MinDifference(planet1[i], planet2[j]));
    }

#ifdef EXPRESS
    // Adjust orb with AstroExpression, if one defined.
    if (!us.fExpOff && FSzSet(us.szExpAsp)) {
      ExpSetN(iLetterV, i);
      ExpSetN(iLetterW, asp);
      ExpSetN(iLetterX, j);
      ExpSetR(iLetterY, rDiff);
      ExpSetR(iLetterZ, rOrb);
      ParseExpression(us.szExpAsp);
      rDiff = RExpGet(iLetterY);
      rOrb  = RExpGet(iLetterZ);
    }
#endif

    // If aspect within orb, return it.
    if (RAbs(rDiff) < rOrb) {
      if (us.fAspectLat && !(RAbs((!us.fAspect3D ? rAngle3D : rAngle) -
        rAspAngle[ASPT(asp)]) < rOrb))
        continue;
      if (prOrb != NULL)
        *prOrb = rDiff;
      return asp;
    }
  }
  return 0;
}


// Very similar to GetAspect(), this determines if there is a parallel or
// contraparallel aspect between the given two planets. The settings and orbs
// for conjunction are used for parallel and those for opposition are used for
// contraparallel.

int GetParallel(CONST GRDOBJR &planet1, CONST GRDOBJR &planet2,
  CONST GRDOBJR &planetalt1, CONST GRDOBJR &planetalt2,
  CONST GRDOBJR &ret1, CONST GRDOBJR &ret2,
  CONST GRDOBJR &retalt1, CONST GRDOBJR &retalt2, int i, int j,
  real *prOrb)
{
  int asp;
  real rDiff, rOrb, azi1, azi2, alt1, alt2, dir1, dir2, altdir1, altdir2,
    retalt1a;

  // Compute the declination of the two planets.
  azi1 = planet1[i];    azi2 = planet2[j];
  alt1 = planetalt1[i]; alt2 = planetalt2[j];
  dir1 = ret1[i];       dir2 = ret2[j];
  altdir1 = retalt1[i]; altdir2 = retalt2[j];
  if (!us.fEquator2 && !us.fParallel2) {
    // If have ecliptic latitude and want equatorial declination, convert.
    EclToEquDir(&azi1, &alt1, &dir1, &altdir1, fFalse, fTrue, fTrue);
    EclToEquDir(&azi2, &alt2, &dir2, &altdir2, fFalse, fTrue, fTrue);
  } else if (us.fEquator2 && us.fParallel2) {
    // If have equatorial declination and want ecliptic latitude, convert.
    EclToEquDir(&azi1, &alt1, &dir1, &altdir1, fFalse, fTrue, fFalse);
    EclToEquDir(&azi2, &alt2, &dir2, &altdir2, fFalse, fTrue, fFalse);
  }

  // Check each vertical aspect type to see if it applies.
  for (asp = 1; asp <= (!us.fDistance ? aOpp : us.nAsp); asp++) {
    if (!FAcceptAspect(i, asp, j))
      continue;
    if (asp == aCon)
      rDiff = alt2 - alt1;
    else if (asp == aOpp)
      rDiff = alt1 + alt2;
    else {
      retalt1a = rAspAngle[ASPT(asp)] / rDegHalf;
      if (RAbs(alt1) > RAbs(alt2))
        alt2 /= retalt1a;
      else
        alt1 /= retalt1a;
      rDiff = ((alt1 >= 0.0) == (alt2 >= 0.0) ? alt1 - alt2 : alt1 + alt2);
    }
    rOrb = GetOrb(i, j, asp);
    if (us.nAppSep == 1) {
      if (FEphSpeeds()) {
        retalt1a = us.nRel > rcTransit ? altdir1 : 0.0;
        rDiff *= RSgn2(altdir2 - retalt1a);
      } else {
        // If no declination velocity, make aspect separating.
        rDiff = RAbs(rDiff);
      }
    } else if (us.nAppSep == 2) {
      // "Waxing" is if bodies on same side, "waning" if on different sides.
      // (This means Parallel is always waxing, Contraparallel always waning.)
      rDiff = RAbs(rDiff) * ((alt1 >= 0.0) == (alt2 >= 0.0) ? -1.0 : 1.0);
    }

#ifdef EXPRESS
    // Adjust parallel orb with AstroExpression, if one defined.
    if (!us.fExpOff && FSzSet(us.szExpAsp)) {
      ExpSetN(iLetterV, i);
      ExpSetN(iLetterW, asp + cAspect);
      ExpSetN(iLetterX, j);
      ExpSetR(iLetterY, rDiff);
      ExpSetR(iLetterZ, rOrb);
      ParseExpression(us.szExpAsp);
      rDiff = RExpGet(iLetterY);
      rOrb  = RExpGet(iLetterZ);
    }
#endif

    // If vertical aspect within orb, return it.
    if (RAbs(rDiff) < rOrb) {
      if (prOrb != NULL)
        *prOrb = rDiff;
      return asp;
    }
  }
  return 0;
}


// Similar to GetAspect() and GetParallel(), this determines if there is a
// distance type aspect between the given two planets.

int GetDistance(CONST PT3R *space1, CONST PT3R *space2,
  CONST GRDOBJR &retlen1, CONST GRDOBJR &retlen2, int i, int j,
  real *prOrb)
{
  int asp;
  real dist1, dist2, rPct, rDiff, rOrb, retlen1a;

  // Compute the distances of and between the two planets.
  dist1 = PtLen(space1[i]); dist2 = PtLen(space2[j]);
  if (us.fSmartCusp && (dist1 <= 0.0 || dist2 <= 0.0))
    return 0;
  if (dist1 <= 0.0 && dist2 <= 0.0)
    rPct = 100.0;
  else
    rPct = (dist1 <= dist2 ? dist1 / dist2 : dist2 / dist1) * 100.0;

  // Check each distance aspect proportion to see if it applies.
  for (asp = 1; asp <= us.nAsp; asp++) {
    if (asp == aOpp || !FAcceptAspect(i, asp, j))
      continue;
    rDiff = rPct -
      (rAspAngle[ASPT(asp == aCon ? aOpp : asp)] / rDegHalf * 100.0);
    rOrb = GetOrb(i, j, asp);

    // If -ga switch in effect, then change the sign of the orb to correspond
    // to whether the aspect is applying or separating. To do this, check the
    // distance velocity vectors to see if the planets are moving toward,
    // away, or are overtaking each other.

    if (us.nAppSep == 1) {
      if (FEphSpeeds()) {
        retlen1a = us.nRel > rcTransit ? retlen1[i] : 0.0;
        rDiff *= RSgn2(retlen2[j]-retlen1a);
      } else {
        // If no distance velocity, make aspect separating.
        rDiff = RAbs(rDiff);
      }
    } else if (us.nAppSep == 2) {
      // "Waxing" is if nearer body applying, "waning" if nearer separating.
      rDiff = RAbs(rDiff) *
        (dist1 <= dist2 ? RSgn2(retlen1[i]) : RSgn2(retlen2[j]));
    }

#ifdef EXPRESS
    // Adjust orb with AstroExpression, if one defined.
    if (!us.fExpOff && FSzSet(us.szExpAsp)) {
      ExpSetN(iLetterV, i);
      ExpSetN(iLetterW, -asp);
      ExpSetN(iLetterX, j);
      ExpSetR(iLetterY, rDiff);
      ExpSetR(iLetterZ, rOrb);
      ParseExpression(us.szExpAsp);
      rDiff = RExpGet(iLetterY);
      rOrb  = RExpGet(iLetterZ);
    }
#endif

    // If distance aspect within orb, return it.
    if (RAbs(rDiff) < rOrb) {
      if (prOrb != NULL)
        *prOrb = rDiff;
      return asp;
    }
  }
  return 0;
}


// Fill in the aspect grid based on the aspects taking place among the planets
// in the present chart. Also fill in the midpoint grid.

flag FCreateGrid(flag fFlip)
{
  int x, y, k, asp;
  real l, rOrb, rT;

  if (!FEnsureGrid())
    return fFalse;
  ClearB((pbyte)grid, sizeof(GridInfo));

  for (y = 0; y <= is.nObj; y++) if (!FIgnore(y))
    for (x = 0; x <= is.nObj; x++) if (!FIgnore(x)) {

      // The parameter 'flip' determines what half of the grid is filled in
      // with the aspects and what half is filled in with the midpoints.

      if (fFlip ? x > y : x < y) {
        if (us.fParallel)
          asp = GetParallel(planet, planet, planetalt, planetalt,
            ret, ret, retalt, retalt, x, y, &rOrb);
        else if (us.fDistance)
          asp = GetDistance(space, space, retlen, retlen, x, y, &rOrb);
        else
          asp = GetAspect(planet, planet, planetalt, planetalt,
            ret, ret, x, y, &rOrb);
        grid->n[x][y] = asp;
        grid->v[x][y] = asp > 0 ? rOrb : 0.0;
      } else if (fFlip ? x < y : x > y) {
        // Calculate midpoint in 2D or 3D.
        if (!us.fHouse3D)
          l = Midpoint2(planet[x], planet[y], us.rRatio);
        else
          SphRatio(planet[x], planetalt[x], planet[y], planetalt[y],
            us.rRatio, &l, &rT);
        k = SFromZ(l);
        grid->n[x][y] = k;
        grid->v[x][y] = l - (real)((k-1)*30);
      } else {
        l = planet[y];
        k = SFromZ(l);
        grid->n[x][y] = k;
        grid->v[x][y] = l - (real)((k-1)*30);
      }
    }
  return fTrue;
}


// This is similar to the previous function; however, this time fill in the
// grid based on the aspects (or midpoints if 'fMidpoint' set) taking place
// among the planets in two different charts, as in the -g -r0 combination.

flag FCreateGridRelation(flag fMidpoint)
{
  int x, y, k, asp;
  real l, rOrb, rT;

  if (!FEnsureGrid())
    return fFalse;
  ClearB((pbyte)grid, sizeof(GridInfo));

  for (y = 0; y <= is.nObj; y++) if (!FIgnore(y) || !FIgnore2(y))
    for (x = 0; x <= is.nObj; x++) if (!FIgnore(x) || !FIgnore2(x)) {
      if (!fMidpoint) {
        // Aspect grids are represented using x,y coordinates, however note
        // that relationship aspect grids have chart #1 down the Y axis.
        if (us.fParallel)
          asp = GetParallel(cp1.obj, cp2.obj, cp1.alt, cp2.alt,
            cp1.dir, cp2.dir, cp1.diralt, cp2.diralt, y, x, &rOrb);
        else if (us.fDistance)
          asp = GetDistance(cp1.pt, cp2.pt, cp1.dirlen, cp2.dirlen,
            y, x, &rOrb);
        else
          asp = GetAspect(cp1.obj, cp2.obj, cp1.alt, cp2.alt,
            cp1.dir, cp2.dir, y, x, &rOrb);
        grid->n[x][y] = asp;
        grid->v[x][y] = asp > 0 ? rOrb : 0.0;
      } else {
        // Calculate midpoint in 2D or 3D.
        if (!us.fHouse3D)
          l = Midpoint2(cp1.obj[x], cp2.obj[y], us.rRatio);
        else
          SphRatio(cp1.obj[x], cp1.alt[x], cp2.obj[y], cp2.alt[y],
            us.rRatio, &l, &rT);
        k = SFromZ(l);
        grid->n[x][y] = k;
        grid->v[x][y] = l - (real)((k-1)*30);
      }
    }
  return fTrue;
}


// Check whether a solar eclipse is taking place anywhere upon the Earth (as
// opposed to visible from a particular location) and if so by what percentage
// of distance overlap. Detects partial, annular, and total solar eclipses.

int NCheckEclipseSolar(int iEar, int iMoo, int iSun, real *prPct)
{
  PT3R pSun, pMoo, pEar, pNear, pUmb, vS2M, vS2E, vE2U, vS2Mu, vS2N;
  real radiS, radiE, radiM, radiU, radiP, lNear, lSM, lSU, lSE, lSN, lEU, dot;

  // Objects must be different, and within rObjDiam[]'s oNorm bound --
  // stars have no size on record (same guard as NCheckEclipseLunar).
  if (iEar == iSun || iEar == iMoo || iMoo == iSun ||
    !FNorm(iEar) || !FNorm(iMoo) || !FNorm(iSun))
    return etUndefined;

  // Calculate radius and coordinates of the objects in km.
  radiS = rObjDiam[iSun] / 2.0;
  radiE = rObjDiam[iEar] / 2.0;
  radiM = rObjDiam[iMoo] / 2.0;

  pSun = space[iSun]; pMoo = space[iMoo]; pEar = space[iEar];
  PtMul(pSun, rAUToKm);
  PtMul(pMoo, rAUToKm);
  PtMul(pEar, rAUToKm);

  // Determine point along Sun/Moon ray nearest the center of Earth.
  PtVec(vS2M, pSun, pMoo);
  PtVec(vS2E, pSun, pEar);
  dot = PtDot(vS2E, vS2M) / PtDot(vS2M, vS2M);
  vS2N = vS2M; PtMul(vS2N, dot);
  pNear = pSun; PtAdd2(pNear, vS2N);
  PtSub2(pNear, pEar); lNear = PtLen(pNear);

  // Determine point of maximum extent of Moon's umbra shadow.
  lSM = PtLen(vS2M);
  lSU = lSM * radiS / (radiS - radiM);
  vS2Mu = vS2M; PtDiv(vS2Mu, lSM);
  pUmb = vS2Mu; PtMul(pUmb, lSU); PtAdd2(pUmb, pSun);
  PtVec(vE2U, pEar, pUmb);
  lSE = PtLen(vS2E);
  lEU = PtLen(vE2U);
  lSN = PtLen(vS2N);
  radiU = radiS * (lSU - lSN) / lSU;
  if (radiU < 0.0)
    radiU = 0.0;

  // If Sun/Moon ray intersects Earth, must be an annular or total eclipse.
  if (lNear - radiU < radiE) {
    if (prPct != NULL)
      *prPct = 100.0;
    if (lSU < lSE && lEU > radiE)
      return etAnnular;
    return etTotal;
  }

  // Check if Earth intersects penumbra shadow, for a partial solar eclipse.
  radiP = (radiS + radiM) / lSM * lSN - radiS;
  if (lNear - radiE < radiP && radiM > 0.0) {
    if (prPct != NULL)
      *prPct = 100.0 - (lNear - radiE) / radiP * 100.0;
    return etPartial;
  }
  return etNone;
}


// Check whether one planet's disk is overlapping another, and if so by what
// percentage of distance overlap. Detects partial, annular, and total solar
// eclipses, along with transits and occulations of other bodies.

int NCheckEclipse(int obj1, int obj2, real *prPct)
{
  real radi0, radi1, radi2, len1, len2, angDiff, ang1, ang2, ang1T, ang2T;

  // Objects that aren't actual things in space can't eclipse or be eclipsed.
  if (!FThing(obj1) || !FThing(obj2))
    return etUndefined;

  // Calculate radius of the two objects in km.
  radi1 = RObjDiam(obj1) / 2.0;
  radi2 = RObjDiam(obj2) / 2.0;
  if (radi1 <= 0.0 && radi2 <= 0.0)
    return etNone;

  // Special check if solar eclipse allowed to happen anywhere on Earth.
  if (us.fEclipseAny && obj1 == oSun && (obj2 == oMoo || FMoons(obj2)) &&
    (us.fMoonMove || ObjOrbit(obj2) == us.objCenter))
    return NCheckEclipseSolar(us.objCenter, obj2, oSun, prPct);

  // Calculate angular distance between center points of the two objects.
  angDiff = SphDistance(planet[obj1], planetalt[obj1],
    planet[obj2], planetalt[obj2]);
  if (us.objCenter == oEar && angDiff > (!us.fEclipseAny ? 0.75 : 1.5))
    return etNone;

  // Calculate angular size in the sky spanned by the two objects.
  len1 = PtLen(space[obj1]) * rAUToKm;
  len2 = PtLen(space[obj2]) * rAUToKm;
  ang1 = RAtnD(radi1 / len1);
  ang2 = RAtnD(radi2 / len2);
  if (us.fEclipseAny) {
    // Shrink angular distance by best case topocentric offset.
    radi0 = RObjDiam(us.objCenter) / 2.0;
    ang1T = RAtnD(radi0 / len1);
    ang2T = RAtnD(radi0 / len2);
    angDiff -= RAbs(ang2T - ang1T);
    if (angDiff < 0.0)
      angDiff = 0.0;
  }
  if (ang1 + ang2 <= angDiff)
    return etNone;

  // Compare angular sizes to distance, to see how much overlap there is.
  if (prPct != NULL)
    *prPct = ang1 == ang2 ? 100.0 :
      100.0 - angDiff / RAbs(ang2 - ang1) * 100.0;
  if (ang1 >= ang2 + angDiff)
    return len1 - radi1 >= len2 + radi2 ? etAnnular : etTotal;
  else if (ang2 >= ang1 + angDiff)
    return len2 - radi2 >= len1 + radi1 ? etAnnular : etTotal;
  if (prPct != NULL)
    *prPct = 100.0 -
      (angDiff - RAbs(ang2 - ang1)) / (Min(ang1, ang2) * 2.0) * 100.0;
  return etPartial;
}


// Check whether a lunar eclipse is taking place as seen from the Earth (or
// other planet) and if so by what percentage of distance overlap. Detects
// penumbral, total penumbral, partial, and total lunar eclipses.

int NCheckEclipseLunar(int iEar, int iMoo, int iSun, real *prPct)
{
  real radiS, radiE, radiM, radiU, radiP, lenS, lenM,
    angDiff, angM, angU, angP, theta;

  // Objects must be different.
  if (iEar == iSun || iEar == iMoo || iMoo == iSun)
    return etUndefined;

  // Objects that aren't actual things in space can't eclipse or be eclipsed.
  if (!FThing(iEar) || !FThing(iMoo) || !FThing(iSun))
    return etUndefined;

  // Stars pass FThing() but sit above rObjDiam[]'s oNorm bound -- the
  // eclipse model only knows solar system bodies with sizes on record.
  if (!FNorm(iEar) || !FNorm(iMoo) || !FNorm(iSun))
    return etUndefined;

  // Calculate angular distance between the Moon and point opposite the Sun.
  angDiff = SphDistance(Mod(planet[iSun] + rDegHalf), -planetalt[iSun],
    planet[iMoo], planetalt[iMoo]);
  if (angDiff > (iEar == oEar ? 2.0 : 18.0))
    return etNone;

  // Calculate radius of the Sun, Earth, and Moon in km.
  radiS = rObjDiam[iSun] / 2.0;
  radiE = rObjDiam[iEar] / 2.0;
  radiM = rObjDiam[iMoo] / 2.0;
  lenS = PtLen(space[iSun]) * rAUToKm;
  lenM = PtLen(space[iMoo]) * rAUToKm;

  //radiU = (radiE - radiS) / lenS * (lenS + lenM) + radiS;
  //radiP = (radiS + radiE) / lenS * (lenS + lenM) - radiS;
  theta = RAsinD((radiS - radiE) / lenS);
  radiU = radiE - lenM * RTanD(theta);
  theta = RAsinD((radiE + radiS) / lenS);
  radiP = (lenS + lenM) * RTanD(theta) - radiS;

  // Calculate angular size in sky of Moon, and Earth's umbra and penumbra.
  angM = RAtnD(radiM / lenM);
  angU = RAtnD(radiU / lenM);
  angP = RAtnD(radiP / lenM);

  // Compare angular sizes to distance, to see how much overlap there is.
  if (angDiff - angM >= angP)
    return etNone;
  else if (angDiff + angM <= angU) {
    if (prPct != NULL)
      *prPct = 100.0 - angDiff / (angU - angM) * 100.0;
    return etTotal;
  } else if (angDiff - angM < angU) {
    if (prPct != NULL)
      *prPct = 100.0 - (angDiff - (angU - angM)) / (angM * 2.0) * 100.0;
    return etPartial;
  } else if (angDiff + angM <= angP) {
    if (prPct != NULL)
      *prPct = (angP - angDiff - angM) / (angP - (angU + angM * 2.0)) * 100.0;
    return etPenumbra2;
  }
  if (prPct != NULL)
    *prPct = 100.0 - (angDiff - (angP - angM)) / (angM * 2.0) * 100.0;
  return etPenumbra;
}


// Check whether an aspect between two objects is also an eclipse. Basically
// a wrapper around NCheckEclipse() and NCheckEclipseLunar().

int NCheckEclipseAny(int obj1, int asp, int obj2, real *prEclipse)
{
  int nEclipse = etUndefined;
  real rEclipse = 0.0;

  if (us.fEclipse && !us.fParallel) {
    if (asp == aCon)
      nEclipse = NCheckEclipse(obj1, obj2, &rEclipse);
    else if (asp == aOpp)
      nEclipse = NCheckEclipseLunar(us.objCenter, obj2, obj1, &rEclipse);
  }
  if (prEclipse != NULL)
    *prEclipse = rEclipse;
  return nEclipse;
}


#ifdef SWISS
// Check whether a solar eclipse is taking place at a particular location upon
// the Earth. Detects partial, annular, and total solar eclipses. Called from
// BmpDarkenKv() to darken parts on the globe that are under a solar eclipse.

int NCheckEclipseSolarLoc(real lon, real lat, real *prPct)
{
  CI ciSav;
  PT3R ptSav[oMoo+1], ptDiff;
  real obj[oMoo+1], alt[oMoo+1], r1, r2, r3, r4, r5, r6;
  EPHQUERY eqp;
  int i, et = etUndefined;
  flag fSav1, fSav2;

  // Save existing chart settings to be restored later.
  ciSav = ciCore;
  fSav1 = us.fEclipseAny; us.fEclipseAny = fFalse;
  fSav2 = us.fTopoPos; us.fTopoPos = 2;
  for (i = oSun; i <= oMoo; i++) {
    ptSav[i] = space[i];
    obj[i] = planet[i]; alt[i] = planetalt[i];
  }

  // Compute the topocentric position of the Sun at a particular location,
  // through the registry like every side call (section 4.1).
  i = oSun;
  OO = lon; AA = lat;
  EphQueryInit(&eqp, JulianDayFromTime(is.T));
  FEphQueryAdd(&eqp, i, 0, us.objCenter, NULL);
  FEphSubmitSide(&eqp);
  if (!FEphRead(&eqp, i, &r1, &r2, &r3, &r4, &r5, &r6))
    goto LDone;
  planet[i] = Mod(r1 + is.rSid); planetalt[i] = r2;
  SphToRec(r4, planet[i], planetalt[i],
    &space[i].x, &space[i].y, &space[i].z);

  // For the Moon, for speed just apply the vector between the Sun positions.
  i = oMoo;
  ptDiff = space[oSun]; PtSub2(ptDiff, ptSav[oSun]);
  PtAdd2(space[i], ptDiff);
  RecToSph3(space[i].x, space[i].y, space[i].z, &planet[i], &planetalt[i]);

  et = NCheckEclipse(oSun, oMoo, prPct);

LDone:
  // Restore chart settings saved earlier.
  ciCore = ciSav;
  us.fEclipseAny = fSav1;
  us.fTopoPos = fSav2;
  for (i = oSun; i <= oMoo; i++) {
    planet[i] = obj[i]; planetalt[i] = alt[i];
    space[i] = ptSav[i];
  }
  return et;
}
#endif


/*
******************************************************************************
** Other Calculations.
******************************************************************************
*/

// Fill out tables based on the number of unrestricted planets in signs by
// element, signs by mode, as well as other values such as the number of
// objects in yang vs. yin signs, in various house hemispheres (north/south
// and east/west), and the number in first six signs vs. second six signs.
// This is used by the -v chart listing and the sidebar in graphics charts.

void CreateElemTable(ET *pet)
{
  int i, s;

  ClearB((pbyte)pet, sizeof(ET));
  for (i = 0; i <= is.nObj; i++) if (!FIgnore(i)) {
    pet->coSum++;
    s = SFromZ(planet[i]);
    pet->coSign[s-1]++;
    pet->coElemMode[(s-1)&3][(s-1)%3]++;
    pet->coElem[(s-1)&3]++; pet->coMode[(s-1)%3]++;
    pet->coYang += FOdd(s);
    pet->coLearn += (s < sLib);
    if (!FCusp(i)) {
      pet->coHemi++;
      s = inhouse[i];
      pet->coHouse[s-1]++;
      pet->coModeH[(s-1)%3]++;
      pet->coMC += (s >= sLib);
      pet->coAsc += (s < sCan || s >= sCap);
    }
  }
  pet->coYin   = pet->coSum  - pet->coYang;
  pet->coShare = pet->coSum  - pet->coLearn;
  pet->coDes   = pet->coHemi - pet->coAsc;
  pet->coIC    = pet->coHemi - pet->coMC;
}


/*
******************************************************************************
** Swiss Ephemeris Calculations.
******************************************************************************
*/

#ifdef SWISS
// On some systems "ret" is defined within system headers.
#undef ret
#include "swephexp.h"
#include "swephlib.h"
#include "sweph.h"
// A.8's fixed sidereal planes, shared with astrolog-ephd so the application
// and the server cannot drift: EPHEMERIS_ACCURACY_REGISTRY.md 4.1. No
// EPHSID_FORK here -- the vendored Swiss sources compile into this binary and
// their swi_precess() and swi_epsiln() take no context.
#include "ephsrv/ephsidplane.h"
// The four astrometric binaries, shared with astrolog-ephd for the same
// reason: EPHEMERIS_ACCURACY_REGISTRY.md 2.4.
#include "ephsrv/ephstarorb.h"
// A mean node or apsis's rates, which Swiss does not return: registry 1.5.
// Shared for the sharpest version of the same reason -- this arithmetic WAS
// duplicated, for eighteen hours, and the copy that did not get it is what
// the suite's server-versus-local leg failed on.
#include "ephsrv/ephnodrate.h"
#define ret cp0.dir

// The ephemeris search path, as the list of directories it actually is.
//
// It used to be a single 256-byte string, appended to by ten scattered
// sprintf2() calls, with the length checked once at the end. That shape
// caused the same failure over and over, because it hid three separate
// problems inside one buffer:
//
//   - The real limit is not 255. swe_set_ephe_path() accepts at most
//     AS_MAXCH-1-13 = 242 characters, and over that it does not truncate,
//     it DISCARDS the path and substitutes SE_EPHE_PATH -- which on Unix
//     is ".:/users/ephe2/:/users/ephe/", two directories from the Swiss
//     author's own machine that have never existed here. So a path
//     between 243 and 254 characters passed Astrolog's check, produced no
//     warning at all, and silently lost every ephemeris file.
//   - "Truncated" was the wrong word for a total loss, so the warning
//     that did fire described the wrong failure.
//   - Nothing dropped directories that do not exist, so a deep build tree
//     or a bundle layout ran out of room on entries that could never have
//     matched anything.
//
// A list fixes all three by construction: entries can be counted,
// deduplicated, and dropped, and the string is a serialization detail
// produced once at the boundary where Swiss demands one.

// Not slack: 20 is Swiss's own ceiling. swe_set_ephe_path() parses with
// swi_cutstr(s, PATH_SEPARATOR, cpos, 20), which stops cutting once it
// has 20 pieces -- so a 21st directory does not get ignored, it gets
// GLUED to the 20th and the pair becomes one nonexistent path. Handing
// Swiss more than it will cut is worse than dropping the extras here,
// where cDropped can say so. ".", exe, 10 -Yi, 3 env, EPHE_DIR is 16.
#define cDirEphemMax 20
#define cchEphemPathMax (AS_MAXCH-1-13)   // swe_set_ephe_path()'s real cap

// PATH_SEPARATOR is a character CLASS, not a separator. Swiss defines it
// as ";:" on Unix meaning "semicolon or colon may be used", and passes it
// to strchr() as a set. Joining with the whole string works -- swi_cutstr
// skips runs of delimiters, so ";:" does not produce an empty entry --
// but it spends two bytes of a 242-byte budget on every join and prints
// diagnostics like ".;:/usr/share/ephem;:/usr/share/font". One character
// is enough. It has to be the semicolon: PATH_SEPARATOR is ";" alone on
// Windows, where a colon would split "C:\ephem" after the drive letter.
#define chEphemSep (PATH_SEPARATOR[0])

typedef struct _EphemDirList {
  char rgsz[cDirEphemMax][cchSzMax];
  flag rgfExplicit[cDirEphemMax];   // the user named this one themselves
  flag rgfHas[cDirEphemMax];        // and it actually holds an ephemeris
  int cDir;
  int cDropped;                // named a directory but had no room
} EDL;


// The files Swiss Ephemeris actually asks a search path for.
//
// Measured, not assumed: strace on a run in a directory containing
// nothing but the binary shows it try sepl_18.se1, semo_18.se1,
// seas_18.se1, sefstars.txt, sedeltat.txt and swe_deltat.txt in EVERY
// entry of the path, in that order, before giving up on each.
//
// A directory holding any one of these is an ephemeris directory. That
// is the whole basis for handing Swiss a path that is known good rather
// than a list of places one might be -- see SwissEnsurePath().
//
// "_18" is the 1800-2399 block the standard distribution ships and the
// one virtually every installation has, so it is tried first and nearly
// always answers immediately. The other blocks are listed so that an
// installation covering only distant dates is still recognised; they
// cost one stat() each, and only on a directory that has already failed
// every common case.

static CONST char *rgszEphemFileQ[] = {
  "sepl_18.se1", "semo_18.se1", "seas_18.se1",
  "sefstars.txt", "seorbel.txt", "seasnam.txt",
  "sedeltat.txt", "swe_deltat.txt", "seleapsec.txt",
  "sepl_00.se1", "sepl_06.se1", "sepl_12.se1",
  "sepl_24.se1", "sepl_30.se1", "seplm18.se1"};

#define cEphemFileQ (int)(sizeof(rgszEphemFileQ) / sizeof(char *))


// Does this directory hold anything Swiss will ask it for?
//
// The name built here must be the name swi_fopen() will build, or this
// answers a different question than the one that matters. It does: Swiss
// copies the directory, appends DIR_GLUE unless one is already there,
// and appends the file name. So does this.
//
// A happy consequence on Windows. The old code asked stat() about the
// DIRECTORY, and MSVC's stat() fails on a bare drive letter and, by its
// own documentation, on a trailing backslash for anything but a root --
// which is how "-Yi1 M:\ephe\" pointing at a perfectly good directory
// once vanished from the search path in silence. Asking about a FILE
// inside it has neither quirk, so the case that caused that bug is now
// answered correctly rather than merely exempted from the check.

static flag FDirHasEphemQ(CONST char *szDir)
{
  char szT[cchSzMax];
  int i, cch;
  flag fSep;

  cch = CchSz(szDir);
  // szExe already ends in a separator and "." does not, so test rather
  // than always inserting one: "//" is harmless on Unix but a doubled
  // backslash after a drive letter is not worth finding out about.
  fSep = (cch > 0 && (szDir[cch-1] == chDirSep || szDir[cch-1] == '/'));
  for (i = 0; i < cEphemFileQ; i++) {
    if (fSep)
      sprintf2(S(szT), "%s%s", szDir, rgszEphemFileQ[i]);
    else
      sprintf2(S(szT), "%s%c%s", szDir, chDirSep, rgszEphemFileQ[i]);
    if (FFileExists(szT))
      return fTrue;
  }
  return fFalse;
}


// Whether a file starts as every JPL DE file does, with its title. Swiss
// takes its sizes from the head of whatever file it is given, and one that
// is not a DE file crashed it.
static flag FJplFileHead(CONST char *szFile)
{
  char rgch[4] = "";
  FILE *file = fopen(szFile, "rb");

  if (file == NULL)
    return fFalse;
  if (fread(rgch, 1, 3, file) != 3)
    rgch[0] = chNull;
  fclose(file);
  return FEqSz(rgch, "JPL");
}


// The JPL file Swiss opens when none is named: the library's own default,
// which only this file's headers define, where it is found, else any JPL
// file this program knows by name, widest first. The last one ships in
// ephem/, so the JPL source works as installed. None found, it is the
// library's, for a message to name.
CONST char *SzJplFileDefault()
{
  static CONST char *rgsz[] = {SE_FNAME_DFT, "de441.eph", "de440.eph",
    "linux_m13000p17000.441", "linux_p1550p2650.440",
    "linux_p1900p2100.441"};
  char szT[cchSzMax];
  int i;

  for (i = 0; i < (int)(sizeof(rgsz)/sizeof(*rgsz)); i++)
    if (FSwissFindFile(rgsz[i], S(szT)) && FJplFileHead(szT))
      return rgsz[i];
  return rgsz[0];
}


// The same question, for a caller outside this file: Ephemeris Settings'
// Test, which says when the folder typed holds nothing.
flag FDirHasEphem(CONST char *szDir)
{
  return FDirHasEphemQ(szDir);
}


// Append one directory to the list, unless it is empty or already
// present.
//
// fExplicit means the user named this directory themselves, with -Yi or
// an environment variable. Those are kept whatever stat() thinks of them.
// Only the guesses -- the working directory, the executable's own
// directory, and the compile-time EPHE_DIR -- are dropped for not
// existing, and that filter exists solely to stop them spending a
// 242-byte budget on directories that can never match.
//
// The distinction is not tidiness. Applying the existence check to -Yi
// was a real bug, described above FDirHasEphemQ(): a directory the user
// named could vanish from the search path with no message at all.
//
// It matters less than it did, because what reaches Swiss is now chosen
// by asking each directory for a file rather than by asking stat() about
// the directory. It is kept because rgfExplicit[] still decides what
// survives a squeeze, and because a -Yi is an instruction about where to
// look for every kind of file Astrolog opens, not only an ephemeris --
// astrolog.as ships "-Yi2 font" for exactly that reason.

// Are these the same directory? Compared with any trailing separator
// ignored, because the candidates arrive in both shapes: the working
// directory is ".", the executable's own directory is built by truncating
// after its separator and so ends in one, and on this machine those are
// frequently the same place. Comparing the strings raw put "." and "./"
// in the path as two entries, which is exactly the sort of thing that
// used to fill a 256-byte buffer.

static flag FEqDirQ(CONST char *sz1, CONST char *sz2)
{
  int cch1 = CchSz(sz1), cch2 = CchSz(sz2);

  while (cch1 > 1 && (sz1[cch1-1] == chDirSep || sz1[cch1-1] == '/'))
    cch1--;
  while (cch2 > 1 && (sz2[cch2-1] == chDirSep || sz2[cch2-1] == '/'))
    cch2--;
  // Case-sensitive, as the raw comparison this replaces was. Windows
  // paths are not, so "C:\\Ephem" and "C:\\ephem" still make two entries
  // there; that is a separate change and not one to slip in here.
  return cch1 == cch2 && FEqRgch(sz1, sz2, cch1, fFalse);
}


static void AddDirEphemQ(EDL *pedl, CONST char *szDir, flag fExplicit)
{
  int i;

  if (!FSzSet(szDir))
    return;
  for (i = 0; i < pedl->cDir; i++)
    if (FEqDirQ(pedl->rgsz[i], szDir)) {
      // Named twice, once as a guess and once by the user. The user's
      // claim on it is the one that matters when the path is trimmed.
      pedl->rgfExplicit[i] |= fExplicit;
      return;
    }
  if (!fExplicit && !FDirExists(szDir))
    return;
  if (pedl->cDir >= cDirEphemMax) {
    pedl->cDropped++;
    return;
  }
  sprintf2(pedl->rgsz[pedl->cDir], cchSzMax, "%s", szDir);
  pedl->rgfExplicit[pedl->cDir] = fExplicit;
  pedl->rgfHas[pedl->cDir] = FDirHasEphemQ(szDir);
  pedl->cDir++;
}


// Join the list into the one string Swiss takes. Returns the number of
// directories that did NOT fit, which is the only interesting failure:
// the caller can say which were lost instead of letting Swiss silently
// swap the whole path for its own defaults.

// Join selected directories into the one string Swiss takes. fWhich picks
// which entries go in: the ones that hold an ephemeris, or all of them.
//
// Returns the number of the user's that did not fit. Entries the USER named survive a
// squeeze and guesses are dropped first, because a -Yi the user typed
// disappearing from the path with no message is the exact failure this
// whole routine exists to prevent -- and a guess that is dropped costs
// nothing, since a guess is only ever a place an ephemeris might be.

#define fJoinFound  fTrue
#define fJoinAll    fFalse

static int CDirJoinEphemQ(CONST EDL *pedl, char *szPath, int cchPath,
  flag fFoundOnly)
{
  flag rgfIn[cDirEphemMax];
  int i, iPass, cch = 0, cchT, cLost = 0;

  // WHICH entries go in is decided in two passes, so that a squeeze drops
  // guesses rather than instructions...
  ClearB((pbyte)rgfIn, sizeof(rgfIn));
  for (iPass = 0; iPass < 2; iPass++)
    for (i = 0; i < pedl->cDir; i++) {
      if (pedl->rgfExplicit[i] != (iPass == 0))
        continue;
      if (fFoundOnly && !pedl->rgfHas[i])
        continue;
      cchT = CchSz(pedl->rgsz[i]) + (cch > 0);
      if (cch + cchT >= cchPath) {
        cLost += pedl->rgfExplicit[i];
        continue;
      }
      rgfIn[i] = fTrue;
      cch += cchT;
    }

  // ...but the ORDER they are written in is the order they were added,
  // which is the documented search precedence: the working directory,
  // then the program's own, then -Yi, then the environment, then the
  // compile-time default. Swiss takes the first hit, so emitting the
  // explicit ones first -- which the two passes above would otherwise do
  // -- would quietly let a -Yi override the working directory. That may
  // even be the better rule, but it is a separate decision and not one
  // to make as a side effect of deciding what fits.
  cch = 0;
  *szPath = chNull;
  for (i = 0; i < pedl->cDir; i++) {
    if (!rgfIn[i])
      continue;
    if (cch > 0)
      cch += sprintf2(szPath + cch, cchPath - cch, "%c", chEphemSep);
    cch += sprintf2(szPath + cch, cchPath - cch, "%s", pedl->rgsz[i]);
  }
  return cLost;
}


// The search path Swiss was actually handed, for a source that reads one of
// Swiss's data files itself and must find the file Swiss would. Empty until
// SwissEnsurePath() has run.
static char szSwissPathSet[AS_MAXCH];

CONST char *SzSwissPathSet()
{
  SwissEnsurePath();
  return szSwissPathSet;
}


// The same path for a person to read, in Ephemeris Settings' Test result:
// "the current folder and /usr/share/ephe" rather than ".;/usr/share/ephe/".
// Each folder once -- the program's own folder is often the current one by
// another spelling, and a trailing separator is not a different folder.

void SzSwissPathShown(char *sz, int cch)
{
  char rgsz[cDirEphemMax+2][cchSzMax], szT[cchSzMax];
  CONST char *pch, *pchEnd;
  int cDir = 0, i, cchT;

  *sz = chNull;
  for (pch = SzSwissPathSet(); *pch; pch = pchEnd + (*pchEnd != chNull)) {
    for (pchEnd = pch; *pchEnd && *pchEnd != chEphemSep; pchEnd++)
      ;
    cchT = (int)(pchEnd - pch);
    while (cchT > 1 && (pch[cchT-1] == chDirSep || pch[cchT-1] == '/'))
      cchT--;
    if (cchT <= 0)
      continue;
    sprintf2(S(szT), "%.*s", cchT, pch);
    for (i = 0; i < cDir && !FEqSz(rgsz[i], szT); i++)
      ;
    if (i < cDir || cDir >= cDirEphemMax+2)
      continue;
    sprintf2(rgsz[cDir++], cchSzMax, "%s", szT);
  }
  for (i = 0; i < cDir; i++)
    sprintf2(sz + CchSz(sz), cch - CchSz(sz), "%s%s",
      i == 0 ? "" : (i == cDir-1 ? " and " : ", "),
      FEqSz(rgsz[i], ".") ? "the current folder" : rgsz[i]);
}


// Where the Swiss Ephemeris finds a file by name: the first folder of its
// search path that holds it, walked as SzSwissPathShown() walks it. An
// empty JPL field in Ephemeris Settings names what this finds, rather than
// the name it looks for.

flag FSwissFindFile(CONST char *szFile, char *szPath, int cch)
{
  char szT[cchSzMax];
  CONST char *pch, *pchEnd;
  int cchT;

  *szPath = chNull;
  if (!FSzSet(szFile))
    return fFalse;
  for (pch = SzSwissPathSet(); *pch; pch = pchEnd + (*pchEnd != chNull)) {
    for (pchEnd = pch; *pchEnd && *pchEnd != chEphemSep; pchEnd++)
      ;
    cchT = (int)(pchEnd - pch);
    while (cchT > 1 && (pch[cchT-1] == chDirSep || pch[cchT-1] == '/'))
      cchT--;
    if (cchT <= 0)
      continue;
    sprintf2(S(szT), "%.*s%c%s", cchT, pch, chDirSep, szFile);
    if (FFileExists(szT)) {
      sprintf2(szPath, cch, "%s", szT);
      return fTrue;
    }
  }
  return fFalse;
}


// Whether a body was answered by a DIFFERENT ephemeris than the one asked
// for since the last reset: the library substitutes Moshier for a missing
// Swiss file (and the Swiss files for a missing JPL one) and still
// succeeds, so a selection whose files are not there computes the Sun and
// Moon anyway. Ephemeris Settings' Test reads this so that is not called
// working. True resets it.
#define grfSwissEph (SEFLG_JPLEPH | SEFLG_SWIEPH | SEFLG_MOSEPH)
static flag fSwissEphSubstituted = fFalse;

flag FSwissEphSubstituted(flag fReset)
{
  flag f = fSwissEphSubstituted;

  if (fReset)
    fSwissEphSubstituted = fFalse;
  return f;
}


// Whether a JPL file answered nothing, given what Swiss returned for a call
// with these flags: a date outside the file's years fails for a star or a
// barycentric position, and anything else comes back from Moshier. If so,
// the flags ask the Swiss files instead, as Swiss itself does when there is
// no JPL file at all.

static flag FSwissJplMissed(int nRet, int32 *piflag)
{
  if (!(*piflag & SEFLG_JPLEPH) || (nRet >= 0 && !(nRet & SEFLG_MOSEPH)))
    return fFalse;
  *piflag = (*piflag & ~(int32)grfSwissEph) | SEFLG_SWIEPH;
  fSwissEphSubstituted = fTrue;
  return fTrue;
}


// Set up path for Swiss Ephemeris to search in for ephemeris files.

// The -bP jpl.file value the path was last set up with.
static char szJplFileSet[cchSzMax*2] = "";
// The suite's "no files anywhere". Not under QTTEST: the MSVC build compiles
// this file once, without it, for the program and the test binary.
flag fNoShippedEphemTest = fFalse;

void SwissEnsurePath()
{
  static EDL edl;
  char szPath[AS_MAXCH], szExe[cchSzMax], szData[cchSzMax], szT[cchSzMax],
    szJplDir[cchSzMax], szShip[cchSzMax+8];
  CONST char *pchDir, *pchJpl;
  char *pch;
  int i, cLost, cFound;
  flag fExplicitEmpty;
#ifdef ENVIRON
  char *env;
#endif

  // The JPL file is part of what this sets up, so a changed -bP jpl.file
  // is a path to set again. Compared here rather than notified, as
  // FEphParamSet() asks of every source that holds something open.
  if (NSwissEphem() == 2 &&
    !FEqSz(szJplFileSet, SzSet(us.rgszEphParam[epJplFile])))
    is.fSwissPathSet = fFalse;
  if (is.fSwissPathSet)
    return;
  ClearB((pbyte)&edl, sizeof(EDL));

  // The directories of the executable and of its data, which differ only
  // for an installed copy (GetDataDir(), io.cpp).
  GetExeDir(S(szExe));
  GetDataDir(S(szData));

  // The current directory, the one holding the executable, and the
  // program's data directory when that is somewhere else.
  AddDirEphemQ(&edl, ".", fFalse);
  AddDirEphemQ(&edl, szExe, fFalse);
  if (!FEqSz(szData, szExe))
    AddDirEphemQ(&edl, szData, fFalse);

  // The directories named by the -Yi switch. A relative one is relative
  // to the program's DATA directory -- the executable's, but for an
  // installed copy -- not to the working directory, which is worth
  // knowing before writing a script: a bundle whose binary sits in
  // Contents/MacOS turned a cwd-relative path into that path prefixed
  // with itself. See QT_TESTING.md.
  for (i = 0; i < 10; i++) {
    pchDir = us.rgszPath[i];
    if (!FSzSet(pchDir))
      continue;
    if ((FCapCh(*pchDir) || FUncapCh(*pchDir) || FNumCh(*pchDir)) &&
      !(pchDir[1] == ':'))
      sprintf2(S(szT), "%s%s", szData, pchDir);
    else
      sprintf2(S(szT), "%s", pchDir);
    AddDirEphemQ(&edl, szT, fTrue);
  }

  // The shipped files, whatever the settings name: without this, emptying
  // the folder in Ephemeris Settings, whose field says that means the
  // program's own, left the planets to the built in formulas and Chiron at
  // 0Ari00. Prometheia's files are looked for there the same way.
  sprintf2(S(szShip), "%sephem", szData);
  if (!fNoShippedEphemTest)
    AddDirEphemQ(&edl, szShip, fFalse);

#ifdef ENVIRON
  // The version specific system environment variable, then the general
  // one, then the version prefix.
  sprintf2(S(szT), "%s%s", ENVIRONVER, szVersionCore);
  for (pch = szT; *pch && *pch != '.'; pch++)
    ;
  while (*pch && (*pch = pch[1]) != chNull)
    pch++;
  env = getenv(szT);
  AddDirEphemQ(&edl, env, fTrue);
  AddDirEphemQ(&edl, getenv(ENVIRONALL), fTrue);
  AddDirEphemQ(&edl, getenv(ENVIRONVER), fTrue);
#endif

  // A directory specified at compile time.
  AddDirEphemQ(&edl, EPHE_DIR, fFalse);

  // Hand Swiss the directories that HAVE an ephemeris, not every one
  // that might.
  //
  // Swiss stores the whole path in a single 256-byte buffer and, when
  // what it is given does not fit, does not truncate -- swe_set_ephe_path
  // throws the entire path away and substitutes its compile-time default.
  // It then re-splits the string and stops after 20 pieces, gluing a
  // 21st directory onto the 20th. Five ordinary directories under a home
  // directory or a CI checkout are enough to exceed 255 characters, and
  // what the user sees is an ephemeris that cannot be found and a
  // diagnostic naming a path they never asked for.
  //
  // Growing that buffer only moves the wall. Astrolog knows how to answer
  // the question instead: each candidate has already been asked whether
  // it holds any file Swiss will look for (FDirHasEphemQ), so the path
  // handed over can be the one or two directories that actually have
  // one. Both are short, so no length or count limit can bind.
  //
  // Normally this is a single directory. It is two when the .se1 files
  // and Swiss's text data (sefstars.txt and friends) are installed
  // apart, which is how this project's own packages are laid out.
  cFound = 0;
  for (i = 0; i < edl.cDir; i++)
    cFound += edl.rgfHas[i];

  if (cFound > 0) {
    cLost = CDirJoinEphemQ(&edl, szPath, cchEphemPathMax + 1, fJoinFound);
    // cLost cannot be nonzero here in any real installation -- these are
    // the directories that answered, and there are one or two of them --
    // but the count is checked rather than assumed, because "it cannot
    // happen" is how the old code came to drop paths in silence.
    if (cLost > 0)
      PrintWarning("Ephemeris path too long even after resolving it. "
        "This should not be reachable; please report it.");
  } else {
    // Nothing answered. Fall back to exactly what this routine did
    // before -- every candidate, in the same order -- because a probe
    // that recognises nothing must not be allowed to make things worse
    // than not probing. A user whose ephemeris is somewhere this does
    // not recognise still gets the old behaviour.
    cLost = CDirJoinEphemQ(&edl, szPath, cchEphemPathMax + 1, fJoinAll);
    // And say so, but ONLY when the user named a directory themselves.
    // A run with no ephemeris at all is supported and quiet: the main
    // planets still compute, because Moshier covers them. Warning on
    // every such run would be noise. Warning when someone typed -Yi and
    // it held nothing is the case that is actually actionable, and it is
    // the one that sent them looking at the path in the first place.
    fExplicitEmpty = fFalse;
    for (i = 0; i < edl.cDir; i++)
      if (edl.rgfExplicit[i])
        fExplicitEmpty = fTrue;
    if (fExplicitEmpty) {
      sprintf2(S(szT), "No ephemeris files in any directory searched. "
        "Looked for %s and %d others in %d directories.",
        rgszEphemFileQ[0], cEphemFileQ - 1, edl.cDir);
      PrintWarning(szT);
    }
  }
  if (edl.cDropped > 0) {
    sprintf2(S(szT), "Too many ephemeris directories: %d past the limit "
      "of %d were ignored.", edl.cDropped, cDirEphemMax);
    PrintWarning(szT);
  }
  // The JPL file (-bP jpl.file). Swiss keeps only the NAME it is given and
  // looks for it on the search path, whatever directory came with it --
  // so a file named with its directory has that directory added to the
  // path, or it would never be found. The parameter was declared, saved,
  // loaded and offered in Ephemeris Settings, and nothing read it until
  // 2026-10-24: every JPL cast opened Swiss's default de431.eph, and a
  // file typed in the dialog changed nothing. Empty restores that
  // default, which is also what Swiss starts with.
  //
  // ONLY while the JPL file is the ephemeris in use. Opening one is not
  // inert: Swiss takes its tidal acceleration, and so Delta-T, from the
  // last lunar ephemeris it opened, so a DE441 file opened here moved a
  // Swiss-files chart's Delta-T by 11.3 seconds at the year 1000 -- 5.6"
  // on the Moon -- merely because a JPL file was configured (measured
  // 2026-10-24, the first draft of this). A chain whose JPL source is not
  // the Swiss bit in force never opens it; selecting it resets the path
  // (EphSourceChanged()), which brings it here.
  szJplDir[0] = chNull;
  pchJpl = NSwissEphem() == 2 ? SzSet(us.rgszEphParam[epJplFile]) : "";
  for (pch = (char *)pchJpl + CchSz(pchJpl); pch > pchJpl &&
    pch[-1] != chDirSep && pch[-1] != '/'; pch--)
    ;
  if (pch > pchJpl) {
    char szDirT[cchSzMax];
    sprintf2(S(szDirT), "%.*s", (int)(pch - pchJpl), pchJpl);
    SzPathDirAbs(szDirT, S(szJplDir));
    i = CchSz(szPath);
    if (i + 1 + CchSz(szJplDir) <= cchEphemPathMax) {
      if (i > 0)
        szPath[i++] = chEphemSep;
      sprintf2(szPath + i, AS_MAXCH - i, "%s", szJplDir);
    }
  }
  swe_set_ephe_path(szPath);
  sprintf2(S(szSwissPathSet), "%s", szPath);
  // Every time, while JPL is in use, and recorded only then. Swiss keeps
  // the name it was last given across casts that never open it, so a
  // record updated by a Swiss-files cast said "default" while Swiss still
  // held a file that was not there: a JPL file typed wrong once, then any
  // cast from the Swiss files, and the right file afterwards was never
  // opened -- JPL "did not work" until restart (found 2026-10-24).
  is.fSwissPathSet = fTrue;
  if (NSwissEphem() == 2) {
    // The record first: finding the default asks for the path just set.
    sprintf2(S(szJplFileSet), "%s", pchJpl);
    if (!FSzSet(pch))
      swe_set_jpl_file(SzJplFileDefault());
    else if (FSwissFindFile(pch, S(szT)) && !FJplFileHead(szT)) {
      // A name no file has, so that Swiss does not open it.
      sprintf2(S(szT), "%s (not a JPL file)", pch);
      swe_set_jpl_file(szT);
    } else
      swe_set_jpl_file(pch);
  }

  // Delta-T is a function of WHICH ephemeris answers: the library takes
  // its tidal acceleration from the moon file's DE number, and
  // swe_set_ephe_path() has just closed every file and re-read that
  // number. A Delta-T cached against the old path is not a value for
  // this one, and the cache is keyed on the date alone.
  is.jdDeltaT = 0.0;
}


CONST int rgObjSwissDef[cCust] = {SE_VULCAN - SE_FICT_OFFSET_1,
  SE_CUPIDO   - SE_FICT_OFFSET_1, SE_HADES    - SE_FICT_OFFSET_1,
  SE_ZEUS     - SE_FICT_OFFSET_1, SE_KRONOS   - SE_FICT_OFFSET_1,
  SE_APOLLON  - SE_FICT_OFFSET_1, SE_ADMETOS  - SE_FICT_OFFSET_1,
  SE_VULKANUS - SE_FICT_OFFSET_1, SE_POSEIDON - SE_FICT_OFFSET_1,
  10/*Hygiea*/, oPho, 136199/*Eris*/,
  136108/*Haumea*/, 136472/*Makemake*/, 225088/*Gonggong*/,
  50000/*Quaoar*/, 90377/*Sedna*/, 90482/*Orcus*/,
  401, 402,
  503, 504, 501, 502,
  606, 605, 608, 604, 603, 602, 601, 607,
  703, 704, 702, 701, 705,
  801, 808, 802,
  901, 903, 902, 904, 905,
  599, 699, 799, 899, 999};
CONST int rgTypSwissDef[cCust] = {
  0, 0, 0, 0, 0, 0, 0, 0, 0,
  1, 2, 1, 1, 1, 1, 1, 1, 1,
  3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3};
int rgObjSwiss[cCust];
int rgTypSwiss[cCust];
int rgPntSwiss[cCust];
int rgFlgSwiss[cCust];

// Bodies the Object Selections dialog offers for a slot. This is a
// convenience list and not a limit: that dialog's field is editable and
// takes the same definition text Object Customization does, so anything
// -Ye<x> accepts can still be typed. Type 0 is a set of orbital elements
// in seorbel.txt, type 1 an MPC minor planet number, type 2 an Astrolog
// object index -- the same encoding rgTypSwissDef[] above uses.
//
// A body listed here still needs its ephemeris file present to compute or
// to name itself; the dialog's Lookup Names button is what reports that,
// by leaving the name as "???" when Swiss Ephemeris can't find it.
CONST OBJSEL rgObjSel[] = {
  // The nine Uranians, as their default orbital element sets.
  {0, SE_VULCAN   - SE_FICT_OFFSET_1, "Vulcan"},
  {0, SE_CUPIDO   - SE_FICT_OFFSET_1, "Cupido"},
  {0, SE_HADES    - SE_FICT_OFFSET_1, "Hades"},
  {0, SE_ZEUS     - SE_FICT_OFFSET_1, "Zeus"},
  {0, SE_KRONOS   - SE_FICT_OFFSET_1, "Kronos"},
  {0, SE_APOLLON  - SE_FICT_OFFSET_1, "Apollon"},
  {0, SE_ADMETOS  - SE_FICT_OFFSET_1, "Admetos"},
  {0, SE_VULKANUS - SE_FICT_OFFSET_1, "Vulkanus"},
  {0, SE_POSEIDON - SE_FICT_OFFSET_1, "Poseidon"},

  // THIS LIST IS THE BUNDLE. Every body below has its ephemeris in
  // ephem/, and every asteroid file in ephem/ is below. That is the rule
  // the list is kept to; tools/check-ephem.sh keeps the files honest from
  // the other side.
  //
  // Chiron and Pholus need no file of their own, and both are type 2 --
  // Astrolog's own objects -- for that reason: seas_18.se1 computes
  // Chiron, and Pholus has a built-in definition from rgTypSwissDef[].
  // Chiron was type 1, asteroid 2060, which Swiss names without having
  // a position for: that needs se02060s.se1, which only /swe carries.
  {2,   oChi, "Chiron"},
  {2,   oPho, "Pholus"},

  // The first 29 main belt asteroids, Ceres to Amphitrite. The first
  // four and Hygiea are first class objects in Astrolog already; they
  // are offered here too because a Uranian or dwarf slot can hold any
  // of them.
  {1,      1, "Ceres"}, {1,      2, "Pallas"}, {1,      3, "Juno"},
  {1,      4, "Vesta"}, {1,      5, "Astraea"}, {1,      6, "Hebe"},
  {1,      7, "Iris"}, {1,      8, "Flora"}, {1,      9, "Metis"},
  {1,     10, "Hygiea"}, {1,     11, "Parthenope"}, {1,     12, "Victoria"},
  {1,     13, "Egeria"}, {1,     14, "Irene"}, {1,     15, "Eunomia"},
  {1,     16, "Psyche"}, {1,     17, "Thetis"}, {1,     18, "Melpomene"},
  {1,     19, "Fortuna"}, {1,     20, "Massalia"}, {1,     21, "Lutetia"},
  {1,     22, "Kalliope"}, {1,     23, "Thalia"}, {1,     24, "Themis"},
  {1,     25, "Phocaea"}, {1,     26, "Proserpina"}, {1,     27, "Euterpe"},
  {1,     28, "Bellona"}, {1,     29, "Amphitrite"},

  // The outer solar system: centaurs, the trans Neptunian dwarfs, and
  // the named objects out to Chiminigagua. This is astromcp's
  // ObjGroup.OUTER, which is where the maintainer keeps the list of
  // outer bodies worth having.
  {1,   7066, "Nessus"}, {1,   8405, "Asbolus"}, {1,  10199, "Chariklo"},
  {1,  15810, "Arawn"}, {1,  19521, "Chaos"}, {1,  20000, "Varuna"},
  {1,  28978, "Ixion"}, {1,  38083, "Rhadamanthus"}, {1,  38628, "Huya"},
  {1,  42355, "Typhon"}, {1,  47171, "Lempo"}, {1,  49036, "Pelion"},
  {1,  50000, "Quaoar"}, {1,  52872, "Okyrhoe"}, {1,  55565, "Aya"},
  {1,  55576, "Amycus"}, {1,  55637, "Uni"}, {1,  65489, "Ceto"},
  {1,  78799, "Xewioso"}, {1,  79360, "Sila-Nunam"}, {1,  90377, "Sedna"},
  {1,  90482, "Orcus"}, {1,  90568, "Goibniu"}, {1, 120347, "Salacia"},
  {1, 136108, "Haumea"}, {1, 136199, "Eris"}, {1, 136472, "Makemake"},
  {1, 145451, "Rumina"}, {1, 145452, "Ritona"}, {1, 174567, "Varda"},
  {1, 208996, "Achlys"}, {1, 225088, "Gonggong"}, {1, 307261, "Mani"},
  {1, 341520, "Mors-Somnus"}, {1, 463368, "Eurytus"}, {1, 471325, "Taowu"},
  {1, 474640, "Alicanto"}, {1, 532037, "Chiminigagua"},};
CONST int cObjSel = (int)(sizeof(rgObjSel) / sizeof(OBJSEL));

// Names this session has seen the ephemeris give for a body number.
//
// There is no name-to-number catalog anywhere: a .se1 file maps its own
// number to a name and nothing maps back, and there are on the order of
// 800,000 of those files, so enumerating them is not an option. What is
// cheap is remembering what has already been resolved. Once the program
// has shown someone that 52872 is Okyrhoe, typing "Okyrhoe" has to work --
// displaying a name and then refusing it is indefensible.
//
// A fixed table rather than an allocated one, deliberately: this is a
// cache, it should never grow without bound, and it must not show up in
// the unfreed-allocation count at exit.

#define cObjSelSeen 256

static struct {
  int nTyp;
  int nObj;
  char szName[cchSzDef];
} rgObjSelSeen[cObjSelSeen];
static int cObjSelSeenUsed = 0;

void ObjSelRemember(int nTyp, int nObj, CONST char *szName)
{
  int i;

  if (szName == NULL || !*szName || FEqSz(szName, szObjUnknown))
    return;
  for (i = 0; i < cObjSelSeenUsed; i++)
    if (rgObjSelSeen[i].nTyp == nTyp && rgObjSelSeen[i].nObj == nObj)
      return;
  if (cObjSelSeenUsed >= cObjSelSeen)
    return;
  rgObjSelSeen[cObjSelSeenUsed].nTyp = nTyp;
  rgObjSelSeen[cObjSelSeenUsed].nObj = nObj;
  sprintf2(S(rgObjSelSeen[cObjSelSeenUsed].szName), "%s", szName);
  cObjSelSeenUsed++;
}


// The other direction: a name this session has been shown, back to the
// body it named. Returns false if it has never been seen.

flag FObjSelRecall(CONST char *szName, int *pnTyp, int *pnObj)
{
  int i;

  for (i = 0; i < cObjSelSeenUsed; i++)
    if (FEqSzI(szName, rgObjSelSeen[i].szName)) {
      *pnTyp = rgObjSelSeen[i].nTyp;
      *pnObj = rgObjSelSeen[i].nObj;
      return fTrue;
    }
  return fFalse;
}


// Resolve a body definition to the name it should display, the same way the
// -Ye switch handler does after setting one (astrolog.cpp). Returns
// szObjUnknown when the ephemeris can't identify it, which for an asteroid
// usually means its file isn't installed rather than that the number is
// wrong.

void SzObjSelName(char *sz, int cchMax, int nTyp, int nObj)
{
  if (nTyp <= 1)
    SwissGetObjName(sz, cchMax, nTyp <= 0 ? -nObj : nObj);
  else if (nTyp >= 5)
    sprintf2(sz, cchMax, "%s",
      FValidPart(nObj) ? ai[nObj-1].name : szObjUnknown);
  else if (nTyp == 4) {
    // A JPL Horizons body, named by asking JPL -- over the network,
    // synchronously, the same way Windows' DlgCustom always has. Before
    // this case existed, a "j" definition fell into the object-index
    // branch below and a Lookup Names on "j2" answered "Moon".
#ifdef JPLWEB
    real rT;
    if (!GetJPLHorizons(nObj, &rT, &rT, &rT, &rT, &rT, &rT, sz))
#endif
      sprintf2(sz, cchMax, "%s", szObjUnknown);
  } else {
    if (nTyp == 3)
      nObj = ObjMoons(nObj);
    sprintf2(sz, cchMax, "%s", FItem(nObj) ? szObjName[nObj] : szObjUnknown);
  }
  // Whatever came back, remember it, so the name just shown is a name the
  // program will accept back.
  ObjSelRemember(nTyp, nObj, sz);
}


// The name a slot takes from the body put in it: the offered list's own
// spelling when the list offers that body, since that is the word the
// Contains field is showing beside it, and otherwise whatever the
// ephemeris calls it. The two part company on one body -- seorbel.txt
// spells the eighth Uranian "Vulcanus" -- and on any body whose file is
// not installed, which the ephemeris can only call "???".

void SzObjSelLabel(char *sz, int cchMax, int nTyp, int nObj)
{
  int i;

  for (i = 0; i < cObjSel; i++)
    if (rgObjSel[i].nTyp == nTyp && rgObjSel[i].nObj == nObj) {
      sprintf2(sz, cchMax, "%s", rgObjSel[i].szName);
      ObjSelRemember(nTyp, nObj, sz);
      return;
    }
  SzObjSelName(sz, cchMax, nTyp, nObj);
}


// "Lookup Names" for one row of the Object Selections dialog: the name
// the definition text "szDef" stands for, and in "szDefNew" the text the
// definition box should show instead, or an empty string to leave it.
//
// A midpoint names itself after its two halves; -Fm moves a position but
// never touches a name. Anything else is the offered list's name for the
// body, or the ephemeris's where the list does not offer it. A plain MPC
// number gets its name put beside it in the definition box, so a row that
// has been looked up stops reading as a bare catalogue number: "10199"
// becomes "10199 Chariklo". Only for a number with nothing else on it --
// the other forms have no number to pair a name with, and a point or flag
// suffix already occupies the space after it.

void ObjSelLookup(char *szName, int cchName, char *szDefNew, int cchDef,
  CONST char *szDef)
{
  OBJDEF od;
  int j, k;

  szDefNew[0] = chNull;
  if (FObjSelMidPair(szDef, &j, &k)) {
    if (FItem(j) && FItem(k))
      sprintf2(szName, cchName, "%.3s/%.3s", szObjDisp[j], szObjDisp[k]);
    else
      sprintf2(szName, cchName, "%s", szObjUnknown);
    return;
  }
  if (!FObjSelParse(szDef, &od)) {
    sprintf2(szName, cchName, "%s", szObjUnknown);
    return;
  }
  SzObjSelLabel(szName, cchName, od.nTyp, od.nObj);
  if (od.nTyp == 1 && od.nPnt <= 0 && od.nFlg <= 0 &&
    !FEqSz(szName, szObjUnknown))
    sprintf2(szDefNew, cchDef, "%d %s", od.nObj, szName);
}


// Whether "Lookup Names" leaves a row's name alone. It used to overwrite
// every row, which cost the user any label of their own: a slot named
// "S/M" came back as "Sun/Moo" for pressing a button about a different
// row. A name is the user's when they typed it since the dialog opened, or
// when it was already their own wording for a definition they have not
// changed. Everything else is looked up: an empty name, an unknown one, a
// name that is only the body's own or its number, and a name left over from
// a body the row no longer holds. "szName0" and "szDef0" are the row as it
// opened, or as the button last left it.

flag FObjSelNameKept(CONST char *szName, CONST char *szName0,
  CONST char *szDef, CONST char *szDef0)
{
  char szAuto[cchSzMax], szT[cchSzMax];

  if (szName[0] == chNull || FEqSz(szName, szObjUnknown) ||
    (FEqSz(szName, szName0) && FEqSz(szName, szDef0)))
    return fFalse;
  if (!FEqSz(szName, szName0))
    return fTrue;
  if (!FEqSz(szDef, szDef0))
    return fFalse;
  ObjSelLookup(S(szAuto), S(szT), szDef0);
  return !FEqSz(szName0, szAuto);
}


// The name an Object Selections row is left with on OK, for both builds.
// szName is what the name box holds and szName0 what it held when the
// dialog opened; the definition and forced position come the same way.
//
// A name the user typed is theirs and is kept. One they did not touch is
// the OLD body's name, and leaving it is what made picking a new body
// look like it did nothing: the slot really did change while every label
// in the chart still read what it used to be. So an untouched name
// follows the definition -- to a new body, onto a midpoint, and off one
// again, which changes neither body number and so needs its own test.
//
// A name box emptied on purpose asks for the same thing. Stored as it
// stood it gave the object an empty label, in every chart and list.

void SzObjSelRowName(char *sz, int cchMax, CONST char *szName,
  CONST char *szName0, CONST OBJDEF *pod, real rForce, int nTyp0, int nObj0,
  real rForce0)
{
  CONST char *pch;
  OBJDEF od;
  flag fBlank, fMid = FForceMid(rForce);
  int j, k;

  for (pch = szName; *pch && *pch <= ' '; pch++)
    ;
  fBlank = (*pch == chNull);
  sprintf2(sz, cchMax, "%s", szName);
  if (!fBlank && !FEqSz(szName, szName0))
    return;
  if (fMid) {
    if (!fBlank && rForce == rForce0)
      return;
    j = ObjForceMid1(rForce); k = ObjForceMid2(rForce);
    if (FItem(j) && FItem(k))
      sprintf2(sz, cchMax, "%.3s/%.3s", szObjDisp[j], szObjDisp[k]);
    return;
  }
  if (!fBlank && pod->nTyp == nTyp0 && pod->nObj == nObj0 &&
    !FForceMid(rForce0))
    return;
  SzObjSelLabel(sz, cchMax, pod->nTyp, pod->nObj);
  // A body nothing here can name is called by its number. It kept the name
  // it had, which is the PREVIOUS body's: a chart labelled Sedna with
  // another body's position.
  if (FEqSz(sz, szObjUnknown)) {
    od = *pod;
    od.nPnt = od.nFlg = 0;
    if (FValidCustom(od.nObj, od.nTyp))
      SzObjDefFormat(sz, cchMax, &od);
  }
}


// Format what a slot's body field should show: one of rgObjSel[]'s names
// when the slot holds exactly that body, otherwise the definition text
// Object Customization uses, including any point and flag suffix. The
// suffix case never takes the name shortcut, so that a slot carrying one
// round trips through the field unchanged rather than being silently
// stripped back to a plain body.

// Read a custom slot's definition out of the four parallel arrays that
// store it. The one place that knows a definition is spread over
// rgTypSwiss/rgObjSwiss/rgPntSwiss/rgFlgSwiss[obj - custLo]; everything
// else handles an OBJDEF.

void ObjDefGet(int obj, OBJDEF *pod)
{
  pod->nTyp = rgTypSwiss[obj - custLo];
  pod->nObj = rgObjSwiss[obj - custLo];
  pod->nPnt = rgPntSwiss[obj - custLo];
  pod->nFlg = rgFlgSwiss[obj - custLo];
}


// Put a definition into a custom slot: the four arrays, plus the side
// effect every write path needs -- a slot pointed at a different body, or
// a different point of one, drops the old body's glyph and draws its name
// instead. A north node is not the planet, so nPnt is part of the
// identity; the calculation flags are not.
//
// The display name is deliberately NOT set here: -Ye always renames, the
// dialogs rename only a name the user left alone, so name policy stays
// with the caller.

void ObjDefSet(int obj, CONST OBJDEF *pod)
{
  if (pod->nTyp != rgTypSwiss[obj - custLo] ||
    pod->nObj != rgObjSwiss[obj - custLo] ||
    pod->nPnt != rgPntSwiss[obj - custLo])
    SetObjGlyphNoneCore(obj);
  rgTypSwiss[obj - custLo] = pod->nTyp;
  rgObjSwiss[obj - custLo] = pod->nObj;
  rgPntSwiss[obj - custLo] = pod->nPnt;
  rgFlgSwiss[obj - custLo] = pod->nFlg;
}


// Is this custom slot redefined to be the center of body of the given
// planet -- the "99" planetary-moon ephemeris entry -- and not
// restricted? Open coded five times before: four wheels in xcharts1.cpp
// with the moon number as a literal, and RObjDiam() with it computed.

flag FObjIsCOBOf(int obj, int objPla)
{
  return FCust(obj) && !ignore[obj] && rgTypSwiss[obj - custLo] == 3 &&
    rgObjSwiss[obj - custLo] == (objPla - oJup + 5)*100 + 99;
}


// Format a definition as the text Object Customization shows and every
// definition field accepts: "h120", "Mar", "2 n", "j2 nHS". The inverse
// of FObjDefParse().

void SzObjDefFormat(char *sz, int cchMax, CONST OBJDEF *pod)
{
  char *pch;
  int cch, cchName;

  if (pod->nTyp != 2)
    sprintf2(sz, cchMax, "%s%d", pod->nTyp <= 0 ? "h" :
      (pod->nTyp == 1 ? "" : (pod->nTyp == 3 ? "m" :
      (pod->nTyp == 4 ? "j" : "A"))), pod->nObj);
  else {
    // The shortest abbreviation that reads back as this object. Three
    // letters is not always one: "Tit" is Titan and never Titania.
    cchName = CchSz(szObjName[pod->nObj]);
    for (cch = pod->nObj < cobLo ? 3 : 4; ; cch++) {
      sprintf2(sz, cchMax, "%.*s", cch, szObjName[pod->nObj]);
      if (cch >= cchName || szObjName[pod->nObj][cch] == ' ' ||
        NParseSz(sz, pmObject) == pod->nObj)
        break;
    }
    if (NParseSz(sz, pmObject) != pod->nObj)
      sprintf2(sz, cchMax, pod->nObj < cobLo ? "%.3s" : "%.4s",
        szObjName[pod->nObj]);
  }
  for (pch = sz; *pch; pch++)
    ;
  if (pod->nPnt > 0 || pod->nFlg > 0)
    *pch++ = ' ';
  if (pod->nPnt > 0)
    *pch++ = (pod->nPnt == 1 ? 'n' : (pod->nPnt == 2 ? 's' :
      (pod->nPnt == 3 ? 'p' : 'a')));
  if (pod->nFlg &  1) *pch++ = 'H';
  if (pod->nFlg &  2) *pch++ = 'S';
  if (pod->nFlg &  4) *pch++ = 'B';
  if (pod->nFlg &  8) *pch++ = 'N';
  if (pod->nFlg & 16) *pch++ = 'T';
  if (pod->nFlg & 32) *pch++ = 'V';
  *pch = chNull;
}


// One half of a midpoint, as the body field shows it: the object's
// display name, unless that name would not read back as this object --
// and then its stock name, which always does. A slot renamed "S/M" is the
// case that matters: shown as a half of another midpoint it made
// "S/M/Mars", which splits at the first slash into "S" and "M/Mars" and
// is refused, so the dialog could not accept the text it had just put in
// its own field and every OK failed until that row was retyped.

static CONST char *SzObjSelMidHalf(int obj)
{
  CONST char *pch;

  for (pch = szObjDisp[obj]; *pch && *pch != '/'; pch++)
    ;
  return *pch == chNull && NObjSelMid(szObjDisp[obj]) == obj ?
    szObjDisp[obj] : szObjName[obj];
}


void SzObjSelDef(char *sz, int cchMax, int iobj)
{
  OBJDEF od;
  int i;

  // A slot forced to a midpoint shows it as A/B, which is both what the
  // user typed and what an astrologer would write.
  if (FForceMid(force[iobj])) {
    sprintf2(sz, cchMax, "%s/%s",
      SzObjSelMidHalf(ObjForceMid1(force[iobj])),
      SzObjSelMidHalf(ObjForceMid2(force[iobj])));
    return;
  }
  ObjDefGet(iobj, &od);
  if (od.nPnt <= 0 && od.nFlg <= 0)
    for (i = 0; i < cObjSel; i++)
      if (rgObjSel[i].nTyp == od.nTyp && rgObjSel[i].nObj == od.nObj) {
        sprintf2(sz, cchMax, "%s", rgObjSel[i].szName);
        return;
      }
  SzObjDefFormat(sz, cchMax, &od);
}


// Parse a body field back. Accepts either a name from rgObjSel[] or the
// definition text Object Customization uses. Returns false only for an
// empty field; the caller still has to check FValidCustom() on the result,
// as the dialogs do.
//
// The definition half is Windows' own parse from DlgCustom, kept in one
// place. Its "if (pch > sz)" guard matters: without it an all-alphabetic
// definition reads its own letters as flags, so "Ven" would set the node
// flag off its own 'n'.

// Whether some object's forced midpoint reads this object's position.
//
// A midpoint set with -Fm is computed in CastChart() from planet[] of its
// two sources, and ComputeEphem() skips computing any restricted object
// above the Moon. So a midpoint of two restricted objects was quietly
// built from whatever those slots happened to hold -- stale values from a
// previous chart, or zero -- and produced a plausible looking position
// that was simply wrong. Nothing said so.
//
// Restricting an object hides it; it should not silently corrupt a
// midpoint that depends on it. Sources are therefore computed regardless,
// and stay hidden, because ignore[] still governs what is drawn.

flag FObjMidSource(int iObj)
{
  int i;

  for (i = 0; i <= cObj; i++)
    if (FForceMid(force[i]) &&
      (ObjForceMid1(force[i]) == iObj || ObjForceMid2(force[i]) == iObj))
      return fTrue;
  return fFalse;
}


// Resolve one midpoint operand to an object index, or -1 for none.
//
// -Fm stores object indexes, so that is what this has to produce -- but an
// index is not what a user has in front of them. Four things all name the
// same body and all now work:
//
//   Sun       a stock object name, which NParseSz() already knew
//   34        an object index, likewise
//   Nessus    the *display* name of a slot. NParseSz() matches szObjName[]
//             only, so a slot renamed by -YD was rejected even though the
//             dialog shows that very name in its own Name column.
//   7066      the ephemeris number of a body, resolved to whichever slot
//             holds it. There is no index for a body that occupies no slot,
//             which is a real limit of -Fm and not something a dialog can
//             paper over -- assign it to a slot first.
//
// A plain number is read as an object index before it is read as an
// ephemeris number, since that is what -Fm itself means by one. The two
// only overlap below 134, where the index reading is the useful one.

// Split a "Contains" field. A midpoint is written the way an astrologer
// writes one -- two bodies with a slash, "Sun/Moo", "Nessus/Orcus",
// "7066/90482" -- and each half goes through NObjSelMid(), so either side
// can be a name, an index, a slot's display name or an ephemeris number.
//
// Returns true and fills both indexes if the field is a midpoint; false if
// it holds no slash, in which case the caller reads it as a body.

flag FObjSelMidPair(CONST char *szIn, int *pn1, int *pn2)
{
  char sz[cchSzMax], *pch;

  sprintf2(S(sz), "%s", szIn);
  for (pch = sz; *pch && *pch != '/'; pch++)
    ;
  if (*pch != '/')
    return fFalse;
  *pch++ = chNull;
  *pn1 = NObjSelMid(sz);
  *pn2 = NObjSelMid(pch);
  return fTrue;
}


// Is this text just a number, as NFromSz() reads one, with nothing after it
// but spaces? Its "~" expressions and "#" hexadecimal count.

static flag FNumSz(CONST char *sz)
{
  if (*sz == '~' || *sz == '#')
    return fTrue;
  if (*sz == '-' || *sz == '+')
    sz++;
  if (!FNumCh(*sz))
    return fFalse;
  while (FNumCh(*sz))
    sz++;
  while (*sz == ' ')
    sz++;
  return *sz == chNull;
}


int NObjSelMid(CONST char *szIn)
{
  int i, n;

  while (*szIn && *szIn <= ' ')
    szIn++;
  if (!*szIn || FEqSz(szIn, szObjSelNone))
    return -1;

  n = NParseSz(szIn, pmObject);
  // As in FObjDefParse(): "12 Victoria" is not object 12.
  if (FItem(n) && (!FNumCh(*szIn) || n != NFromSz(szIn) || FNumSz(szIn)))
    return n;

  for (i = 0; i <= cObj; i++)
    if (szObjDisp[i] != NULL && FEqSz(szIn, szObjDisp[i]))
      return i;

  if (FObjSelAsteroid(szIn, &n) && n > 0)
    for (i = custLo; i <= custHi; i++)
      if (rgTypSwiss[i - custLo] == 1 && rgObjSwiss[i - custLo] == n)
        return i;
  return -1;
}


// Is this trailing run of letters a point/flag suffix, rather than a
// body's name? Only if every letter in it is one of the suffix letters.
//
// The body field may carry the name beside the number -- "10199
// Chariklo" -- which Lookup Names writes there so a looked up row stops
// reading as a bare catalogue number. Without this check that name is
// read as a run of flags: "Chariklo" alone would set the apsis marker
// off its own 'a'.

flag FObjSelFlagRun(CONST char *szRun)
{
  CONST char *szFlag = "nspaHSBNTV", *pch, *pchT;

  if (*szRun == chNull)
    return fFalse;
  for (pch = szRun; *pch; pch++) {
    for (pchT = szFlag; *pchT && *pchT != *pch; pchT++)
      ;
    if (*pchT == chNull)
      return fFalse;
  }
  return fTrue;
}


// Is what follows a number the rest of a provisional designation, as the
// " KZ39" of "2010 KZ39" is? Two letters and at most digits after them.

static flag FObjSelProvisional(int n, CONST char *sz)
{
  if (!FBetween(n, 1800, 2199))
    return fFalse;
  while (*sz == ' ')
    sz++;
  if (!FCapCh(ChCap(sz[0])) || !FCapCh(ChCap(sz[1])))
    return fFalse;
  for (sz += 2; FNumCh(*sz); sz++)
    ;
  return *sz == chNull;
}


// Which asteroid a text means, as the number -Yeb and the settings use: the
// MPC number, or the SPK-ID of a body without one. Accepts the number, the
// number with the body's name beside it ("433 Eros", which Lookup Names
// writes), or a name or designation by itself. False for a text that means
// no body: "2010 KZ39" is not asteroid 2010, which is what reading the
// digits a text starts with made it until 2026-12-12.
//
// Names are known to the Object Selections list, to this session, and to
// Ephemeris Prometheia's catalogs where that is compiled in.

flag FObjSelAsteroid(CONST char *szIn, int *pnObj)
{
  char sz[cchSzMax], szName[cchSzMax], *pch;
  int i, n, nT = 0;

  while (*szIn && *szIn <= ' ')
    szIn++;
  sprintf2(S(sz), "%s", szIn);
  for (pch = sz + CchSz(sz); pch > sz && (uchar)pch[-1] <= ' '; pch--)
    ;
  *pch = chNull;
  if (*sz == chNull)
    return fFalse;
  if (FNumSz(sz)) {
    *pnObj = NFromSz(sz);
    return fTrue;
  }
  for (i = 0; i < cObjSel; i++)
    if (rgObjSel[i].nTyp == 1 && FEqSzI(sz, rgObjSel[i].szName)) {
      *pnObj = rgObjSel[i].nObj;
      return fTrue;
    }
  if (FObjSelRecall(sz, &i, &n) && i == 1) {
    *pnObj = n;
    return fTrue;
  }
  if (FEphPromBodyFind(sz, pnObj))
    return fTrue;

  // A number, and what stands beside it has to be that body's name.
  for (pch = sz; FNumCh(*pch); pch++)
    ;
  if (pch == sz || *pch != ' ')
    return fFalse;
  while (*pch == ' ')
    pch++;
  n = NFromSz(sz);
  SzObjSelLabel(S(szName), 1, n);
  if (FEqSzI(pch, szName) || (FEphPromBodyFind(pch, &nT) && nT == n)) {
    *pnObj = n;
    return fTrue;
  }
  // Without Prometheia there are only the Swiss files to ask, and they name
  // no body they have no file for: the number is taken at its word then.
  if (!cEphSrcPrometheia && FEqSz(szName, szObjUnknown) &&
    !FObjSelProvisional(n, pch)) {
    *pnObj = n;
    return fTrue;
  }
  return fFalse;
}


// Parse the definition half of a body field -- "h120", "Mar", "2 n",
// "j2 nHS" -- into an OBJDEF. A text that means no body comes back as one
// FValidCustom() refuses, type 2 and object -1; false is only an empty one.
//
// This is Windows' own parse from DlgCustom, and this is the only copy.
// There were three: here, ParseCustomDefQt() in qtdialog.cpp, and open
// coded inside DlgCustom itself. Three copies of a parse that reads
// trailing letters as flags is three places for the same subtle fault,
// and they had already drifted -- only this one had the FObjSelFlagRun()
// guard that stops a body's name being read as a run of flags.

flag FObjDefParse(CONST char *szIn, OBJDEF *pod)
{
  char sz[cchSzMax], szAll[cchSzMax], szName[cchSzDef], *pch, *pchEnd, *pchT;
  int j, k, nPnt = 0, nFlg = 0;
  flag fFlag, f, fPunct;
  int nWhole;

  while (*szIn && *szIn <= ' ')
    szIn++;
  if (!*szIn)
    return fFalse;
  sprintf2(S(sz), "%s", szIn);
  for (pch = sz; *pch; pch++)
    ;
  while ((uchar)pch[-1] <= ' ')
    *--pch = chNull;
  sprintf2(S(szAll), "%s", sz);
  // A name with punctuation in it, or of more than one word, is looked up
  // whole before the cut below: "O'Connor" is not the object "O".
  for (pchT = sz; *pchT >= 'A' || FNumCh(*pchT) || *pchT == ' ' ||
    (uchar)*pchT >= 0x80; pchT++)
    ;
  fPunct = *pchT != chNull;
  nWhole = FNumCh(*sz) ? -1 : NParseSz(sz, pmObject);
  if (nWhole < 0 && (fPunct || !FNumCh(*sz)) && FObjSelAsteroid(sz, &j)) {
    pod->nTyp = 1; pod->nObj = j; pod->nPnt = pod->nFlg = 0;
    return fTrue;
  }
  pchEnd = pch;
  for (pch--; pch > sz && *pch >= 'A'; pch--)
    ;
  if (pch >= sz && *pch < '0')
    *pch = chNull;
  pch = sz;
  k = (*pch == 'h' ? 0 : (*pch == 'm' ? 3 : (*pch == 'j' ? 4 :
    (*pch == 'A' ? 5 : (FNumCh(*pch) ? 1 : 2)))));
  // A type letter is one only in front of a number: "A3" is an Arabic
  // part, "Asc" and "Apo" are objects that happen to start with it.
  if ((k == 0 || k >= 3) && !FNumCh(pch[1]))
    k = 2;
  // And a number is one only when nothing but flags follows its digits:
  // "433n" is asteroid 433's node, "2nd" is a cusp.
  if (k == 1) {
    for (pchT = pch; FNumCh(*pchT); pchT++)
      ;
    if (*pchT >= 'A' && !FObjSelFlagRun(pchT))
      k = 2;
  }
  if (k == 0 || k >= 3)
    pch++;
  j = (k == 2 ? NParseSz(pch, pmObject) : NFromSz(pch));
  // NParseSz() reads digits it can match to no name as an object index, so
  // "50foo" was object 50. No object's name starts with its own index.
  if (k == 2 && FNumCh(*pch) && j == NFromSz(pch))
    j = -1;
  // Nor is what stands before a name's punctuation the name: "'Oumuamua".
  if (k == 2 && fPunct)
    j = nWhole;
  for (pch = pchEnd-1; pch > sz && *pch >= 'A'; pch--)
    ;
  fFlag = pch > sz && FObjSelFlagRun(pch+1);
  // "1203 Nanna" is spelt in flag letters and is that asteroid's name.
  if (k == 1 && fFlag) {
    SzObjSelLabel(S(szName), 1, j);
    fFlag = !FEqSz(pch+1, szName);
  }
  // Text that is none of Astrolog's own objects is an asteroid's number,
  // its name, or both: the whole of it, or all but its point and flag
  // letters. After a number other such letters are flags ("2010 SN").
  if (k == 1 || (k == 2 && !FValidObj(j)) || (k == 5 && !FValidPart(j))) {
    f = (k != 1 || !fFlag) && FObjSelAsteroid(szAll, &j);
    if (f)
      fFlag = fFalse;
    else if (fFlag) {
      szAll[(int)(pch+1 - sz)] = chNull;
      f = FObjSelAsteroid(szAll, &j);
    }
    k = f ? 1 : 2;
    if (!f)
      j = -1;
  }
  if (fFlag)
    for (pch = pchEnd-1; pch > sz && *pch >= 'A'; pch--) {
      if (*pch == 'n') nPnt = 1;
      if (*pch == 's') nPnt = 2;
      if (*pch == 'p') nPnt = 3;
      if (*pch == 'a') nPnt = 4;
      if (*pch == 'H') nFlg |= 1;
      if (*pch == 'S') nFlg |= 2;
      if (*pch == 'B') nFlg |= 4;
      if (*pch == 'N') nFlg |= 8;
      if (*pch == 'T') nFlg |= 16;
      if (*pch == 'V') nFlg |= 32;
    }
  // "Sedna" is the body, not whatever the custom slot of that name holds: a
  // slot that names another slot has no position.
  if (k == 2 && FCust(j)) {
    k = rgTypSwissDef[j - custLo];
    j = rgObjSwissDef[j - custLo];
  }
  pod->nTyp = k; pod->nObj = j; pod->nPnt = nPnt; pod->nFlg = nFlg;
  return fTrue;
}


// Parse a body field back. Accepts a name from rgObjSel[], any name the
// ephemeris has already been asked about this session, or the definition
// text Object Customization uses, which is also where any other body's name
// or designation is looked up. Returns false only for an empty field; the
// caller still has to check FValidCustom() on the result, as the dialogs
// do.

flag FObjSelParse(CONST char *szIn, OBJDEF *pod)
{
  int i;

  while (*szIn && *szIn <= ' ')
    szIn++;
  if (!*szIn)
    return fFalse;

  // A name from the list wins, and never carries a suffix.
  for (i = 0; i < cObjSel; i++)
    if (FEqSzI(szIn, rgObjSel[i].szName)) {
      pod->nTyp = rgObjSel[i].nTyp; pod->nObj = rgObjSel[i].nObj;
      pod->nPnt = pod->nFlg = 0;
      return fTrue;
    }

  // Then anything the ephemeris has already been asked about this session.
  if (FObjSelRecall(szIn, &pod->nTyp, &pod->nObj)) {
    pod->nPnt = pod->nFlg = 0;
    return fTrue;
  }
  return FObjDefParse(szIn, pod);
}


// Given an object index and a Julian Day time, get ecliptic longitude and
// latitude of the object and its velocity and distance from the Earth or
// Sun. This basically just calls the Swiss Ephemeris calculation function to
// actually do it. Because this is the one of the only routines called from
// Astrolog, this routine has knowledge of and uses both Astrolog and Swiss
// Ephemeris definitions, and does things such as translation to indices and
// formats of Swiss Ephemeris.

// Map a standard body index to its Swiss Ephemeris body index, for a
// custom slot defined to point at another object (type 2). This list
// exists once on purpose: FSwissPlanet()'s direct and central-object
// translations used to carry line-identical copies of it.

static flag FSwissFromObj(int obj, int *piobj)
{
  if (obj <= oEar)
    *piobj = SE_EARTH;
  else if (obj <= oPlu)
    *piobj = obj-1;
  else if (obj == oChi)
    *piobj = SE_CHIRON;
  else if (FBetween(obj, oCer, oVes))
    *piobj = obj - oCer + SE_CERES;
  else if (obj == oVul)
    *piobj = SE_VULCAN;
  else if (FUranian(obj))
    *piobj = obj - uranLo + SE_FICT_OFFSET_1;
  else if (obj == oPho)
    *piobj = SE_PHOLUS;
  else
    return fFalse;
  return fTrue;
}


// Build the Swiss Ephemeris iflag bitmask from the common settings shared
// by all five Swiss computation functions: ephemeris type, sidereal mode,
// nutation, and true-position. The heliocentric/barycentric and
// topocentric flags vary by caller (which center, which object, whether
// topo applies at all) and are added inline after this call. Has the side
// effect of calling swe_set_sid_mode() when sidereal mode is on.

static int GetSwissFlags()
{
  int iflag;

  iflag = SEFLG_SPEED;
  // The ephemeris bit is the current Swiss-family work's own source's
  // (ephem.cpp, NSwissEphem): the chain's first Swiss-family source,
  // borrowed around a delegated call when a chain's SECOND source is
  // answering. Under every single-source chain the bit is the source
  // named, which is what the old us.nSwissEph mapping produced.
  iflag |= (NSwissEphem() <= 0 ? SEFLG_SWIEPH :
    (NSwissEphem() == 1 ? SEFLG_MOSEPH : SEFLG_JPLEPH));
  if (us.fSidereal) {
    swe_set_sid_mode(!us.fSidereal2 ? SE_SIDM_FAGAN_BRADLEY :
      SE_SIDBIT_SSY_PLANE, 0.0, 0.0);
    iflag |= SEFLG_SIDEREAL;
  }
  if (us.fNoNutation)
    iflag |= SEFLG_NONUT;
  if (us.fTruePos)
    iflag |= SEFLG_TRUEPOS;
  return iflag;
}


// Decide what one object IS to the Swiss Ephemeris: its body id, its
// central body when the chart centers on an unusual one, the SEFLG_* bits
// the settings dictate, and the node/apsis point when the object is one.
// This is the half of FSwissPlanet() that reads Astrolog's settings; the
// other half asks Swiss and is below. Split so that the Ephemeris Server
// backend can ask the same question and send the answer over the wire.
//
// A custom object's definition flags (OBJDEF.nFlg) invert settings for the
// duration of the decision and are restored on every way out, so a caller
// sees the settings it had. Returns fFalse for an object Swiss cannot
// compute at all (the South Node, a custom body that maps to nothing, a
// center that is the body itself).

flag FSwissPlanetSpec(int ind, int indCent, SWISSSPEC *pss)
{
  int iobj, iobjCent = -1, iflag, nTyp, nPnt = 0, nFlg = 0, ix;
  OBJDEF od;
  flag fHelio = (indCent != oEar), fFail = fFalse;

  // Convert Astrolog object index to Swiss Ephemeris index.
  if (ind == oEar)
    iobj = SE_EARTH;
  else if (ind <= oPlu)
    iobj = ind-1;
  else if (ind == oChi)
    iobj = SE_CHIRON;
  else if (FBetween(ind, oCer, oVes))
    iobj = ind - oCer + SE_CERES;
  else if (ind == oNod) {
    // The TRUE node through swe_nod_aps when the chart is TOPOCENTRIC, for
    // the same reason the server does it (ephsrv/ephswiss.h): Swiss does
    // not serve the Moon's named points topocentrically and does not say
    // so. Asked with SEFLG_TOPOCTR they return the GEOCENTRIC position
    // unchanged while the rate columns move, so the position and the speed
    // beside it describe different observers. Measured on Lilith at two
    // sites 10,000 km apart, both answered 24Sco57'04" -- identical to each
    // other and to the geocentric place -- while the latitude rate differed
    // from the geocentric one and not from each other.
    //
    // The error is the lunar parallax, up to about a degree, against the
    // 0.06 arcsec by which swe_nod_aps's direction differs from the named
    // body's. GEOCENTRIC CHARTS ARE UNTOUCHED and keep the named body,
    // whose direction is the better of the two.
    if (us.fTrueNode && !(us.fTopoPos && !fHelio))
      iobj = SE_TRUE_NODE;
    else if (us.fTrueNode) {
      iobj = SE_MOON;
      nPnt = 1;      // nNodMethod is SE_NODBIT_OSCU from us.fTrueNode below.
    }
    else {
      // The MEAN node through swe_nod_aps rather than the named
      // SE_MEAN_NODE body, for its DISTANCE. Swiss answers the same
      // question twice and the two differ: the named body returns the
      // Moon's mean distance CONSTANT, 384,400 km, with zero latitude and
      // distance rates, while swe_nod_aps returns the radius the mean
      // orbit actually has at the node -- 368,148.6 km at J2000, 16,251 km
      // less -- and real rates. The direction is the same to 8.7e-13
      // degrees, so nothing a chart shows as a position moves.
      //
      // A constant is not a distance to anything, and the node visibly
      // moves, so the constant cannot be right. It matters because the
      // distance is LOAD-BEARING: a node is computed geocentrically
      // whatever the chart's centre and then re-centred in space
      // (ComputeEphem's "Nodes and Lilith are always generated geocentric"
      // block), so a heliocentric or planet-centred chart put the node
      // 4.18 arcsec out. Found by the Ephemeris Prometheia cross-test,
      // whose engine computes the radius and whose disagreement with us
      // was the symptom.
      //
      // Only the MEAN node changes. Measured across all four built-in
      // points: the mean apogee is already identical in both forms, and
      // the true node and osculating apogee already agree in distance.
      iobj = SE_MOON;
      nPnt = 1;      // nNodMethod is set from us.fTrueNode below.
    }
  }
  else if (ind == oSou)
    return fFalse;
  else if (ind == oLil) {
    // Lilith likewise, and the same topocentric caveat -- see the node
    // above. The NATURAL (interpolated) apogee is the one case that cannot
    // move: swe_nod_aps has SE_NODBIT_MEAN, _OSCU, _OSCU_BAR and _FOCAL and
    // no interpolated method at all, so there is nowhere else to get it.
    // A topocentric natural apogee therefore keeps Swiss's answer and stays
    // wrong by the parallax; EPHEMERIS_ACCURACY_REGISTRY.md 2.9 records it
    // with its size rather than leaving it to be rediscovered. The server
    // refuses that combination instead, which it can afford to do because a
    // protocol has an error code and a chart column does not.
    if (us.fNaturalNode)
      iobj = SE_INTP_APOG;
    else if (us.fTopoPos && !fHelio) {
      iobj = SE_MOON;
      nPnt = 4;      // the aphelion/apogee; method from us.fTrueNode below
    } else
      iobj = us.fTrueNode ? SE_OSCU_APOG : SE_MEAN_APOG;
  } else if (FCust(ind)) {
    ObjDefGet(ind, &od);
    iobj = od.nObj;
    nTyp = od.nTyp;
    nPnt = od.nPnt;
    nFlg = od.nFlg;
    if (nTyp != 2)
      iobj += (nTyp <= 0 ? SE_FICT_OFFSET_1 : (nTyp == 1 ? SE_AST_OFFSET :
        SE_PLMOON_OFFSET));
    else if (!FSwissFromObj(iobj, &iobj))
      return fFalse;
    if (nFlg > 0) {
      if (nFlg & 1)  inv(fHelio);
      if (nFlg & 2)  inv(us.fSidereal);
      if (nFlg & 4)  inv(us.fBarycenter);
      if (nFlg & 8)  inv(us.fTrueNode);
      if (nFlg & 16) inv(us.fTruePos);
      if (nFlg & 32) inv(us.fTopoPos);
    }
  } else
    iobj = ind;

  // Convert Astrolog calculation settings to Swiss Ephemeris flags.
  iflag = GetSwissFlags();
  pss->nSidMode = !us.fSidereal2 ? SE_SIDM_FAGAN_BRADLEY : SE_SIDBIT_SSY_PLANE;
  if (fHelio && !FNodal(ind))
    iflag |= (us.fBarycenter ? SEFLG_BARYCTR : SEFLG_HELCTR);
  else if (!fHelio && ind <= oSun && us.fBarycenter)
    iflag |= SEFLG_BARYCTR;
  pss->topoLon = -OO; pss->topoLat = AA; pss->topoElv = us.elvDef;
  if (us.fTopoPos && !fHelio) {
    iflag |= SEFLG_TOPOCTR;
    if (us.fTopoPos > 1)      // Special value for faster lookup.
      iflag &= ~SEFLG_SPEED;
  }

  // The central body, when the chart orbits an unusual one.
  if (nPnt == 0) {
    if (!(indCent <= oSun || indCent > oNorm || FNodal(ind) ||
      FNodal(indCent))) {
      // Alternate position orbiting an unusual central object.
      if (indCent <= oPlu)
        iobjCent = indCent-1;
      else if (indCent == oChi)
        iobjCent = SE_CHIRON;
      else if (FBetween(indCent, oCer, oVes))
        iobjCent = indCent - oCer + SE_CERES;
      else if (FCust(indCent)) {
        ObjDefGet(indCent, &od);
        iobjCent = od.nObj;
        ix = od.nTyp;
        if (ix == 4)
          iobjCent = (fHelio ? SE_SUN : SE_EARTH);
        else if (ix != 2)
          iobjCent += (ix <= 0 ? SE_FICT_OFFSET_1 : (ix == 1 ? SE_AST_OFFSET :
            SE_PLMOON_OFFSET));
        else if (!FSwissFromObj(iobjCent, &iobjCent)) {
          fFail = fTrue;
          goto LRestore;
        }
      } else {
        fFail = fTrue;
        goto LRestore;
      }
      // Can happen if object customized to be a COB.
      if (iobj == iobjCent) {
        fFail = fTrue;
        goto LRestore;
      }
    }
  } else if (us.fNaturalNode && iobj == SE_MOON && (nPnt == 3 || nPnt == 4)) {
    // Special case to get access to SE_INTP_APOG and SE_INTP_PERG.
    iobj = (nPnt == 3 ? SE_INTP_PERG : SE_INTP_APOG);
    nPnt = 0;
  }
  pss->nNodMethod = us.fTrueNode ? SE_NODBIT_OSCU : SE_NODBIT_MEAN;

  // The label is reached by fall-through on success, and by goto from the
  // central-object branches above, which can bail after a custom body's
  // definition flags were inverted in place -- the restore below must run
  // on every way out.
LRestore:
  if (nFlg > 0) {
    if (nFlg & 2)  inv(us.fSidereal);
    if (nFlg & 4)  inv(us.fBarycenter);
    if (nFlg & 8)  inv(us.fTrueNode);
    if (nFlg & 16) inv(us.fTruePos);
    if (nFlg & 32) inv(us.fTopoPos);
  }
  if (fFail)
    return fFalse;
  pss->iobj = iobj;
  pss->iobjCent = iobjCent;
  pss->iflag = iflag;
  pss->nPnt = nPnt;
  return fTrue;
}


// A.8 plane 2 for this program's own Swiss path. The anchor is Fagan/Bradley,
// which is the only sidereal base Astrolog offers, and it is a constant: t0
// and the MEAN ayanamsa there do not depend on the chart, so the plane's
// origin is worked out once. SEFLG_NONUT on that lookup is load-bearing --
// without it the anchor is the TRUE ayanamsa at t0, the arc from the true
// equinox, and placing it on the mean ecliptic of t0 moves the origin by the
// nutation in longitude there (-3.311" for Fagan/Bradley). The server made
// exactly that mistake and the other project's cross-test found it in an
// hour. The server went on 2026-10-25, its gate with it; the live server
// group's sidereal-plane scenario still asks this of Prometheia's daemon,
// and 3.3" is eleven times that group's 0.3" bound.
static void ApplySidPlaneLocal(double *xx)
{
  static EPHSIDPLANE sp;
  static flag fReady = fFalse;
  char serr[AS_MAXCH];

  if (!fReady) {
    double t0 = ayanamsa[SE_SIDM_FAGAN_BRADLEY].t0, a0 = 0.0;
    if (ayanamsa[SE_SIDM_FAGAN_BRADLEY].t0_is_UT)
      t0 += swe_deltat(t0);
    if (swe_get_ayanamsa_ex(t0, SEFLG_SWIEPH | SEFLG_NONUT, &a0, serr) < 0)
      return;                  // leave the tropical answer rather than guess
    sp.plane = 2;
    sp.t0Et = t0;
    sp.A0 = a0;
    sp.lonOrigin = SidPlaneOrigin(t0, a0);
    fReady = fTrue;
  }
  ApplySidPlane(&sp, fFalse, xx);
}

// The same for a body: the same call, body, centre and flags at an offset
// instant. A stencil point Swiss will not answer abandons the differencing
// and leaves Swiss's own rates, as for a node.
typedef struct {
  double jde;
  CONST SWISSSPEC *pss;
  int32 iflagCall;
} CALCRATECTX;

static int FCalcRatePointLocal(void *pv, double dj, double *xx)
{
  CALCRATECTX *p = (CALCRATECTX *)pv;
  char serr[AS_MAXCH];
  int32 nRet;

  // Positions only, as astrolog-ephd's FSrvCalcRatePoint() asks: the
  // stencil never reads a point's rates, and the two must stay
  // bit-identical.
  if (p->pss->iobjCent < 0)
    nRet = swe_calc(p->jde + dj, p->pss->iobj, p->iflagCall & ~SEFLG_SPEED,
      xx, serr);
  else
    nRet = swe_calc_pctr(p->jde + dj, p->pss->iobj, p->pss->iobjCent,
      p->iflagCall & ~SEFLG_SPEED, xx, serr);
  return nRet >= 0;
}

// What EphNodRateDiff() needs to re-ask for the same point at an offset
// instant: registry 1.5. Everything here is the answered row's own -- the
// same body, the same point, the same flags, the same frame rotation -- or
// the difference would be of two different quantities.
typedef struct {
  double jde;
  CONST SWISSSPEC *pss;
  int32 iflagNode, iflagCall;
  flag fRotNode;
} NODRATECTX;

// One stencil point. Returns fFalse if Swiss will not answer there, which
// abandons the differencing and leaves the row's own rates alone -- see the
// header, and note this happens at an ephemeris file's edge rather than
// never.
static int FNodRatePointLocal(void *pv, double dj, double *xx)
{
  NODRATECTX *p = (NODRATECTX *)pv;
  double xnasc[6], xndsc[6], xperi[6], xaphe[6], *px;
  char serr[AS_MAXCH];
  int ix;

  if (swe_nod_aps(p->jde + dj, p->pss->iobj, p->iflagNode,
    p->pss->nNodMethod, xnasc, xndsc, xperi, xaphe, serr) < 0)
    return fFalse;
  switch (p->pss->nPnt) {
  case 1:  px = xnasc; break;  // North node
  case 2:  px = xndsc; break;  // South node
  case 3:  px = xperi; break;  // Perihelion point
  default: px = xaphe; break;  // Aphelion point
  }
  for (ix = 0; ix < 6; ix++)
    xx[ix] = px[ix];
  if (p->fRotNode)
    RotateNodeToFixedFrame(p->jde + dj, p->iflagCall, xx);
  return fTrue;
}

// The Swiss Ephemeris time argument (TT) for a Julian Day in UT: the day plus
// delta T, the user's own if they gave one. Cached on the day, because a cast
// asks for it once per object.
static real RJdeSwiss(real jd)
{
  if (jd != is.jdDeltaT) {
    is.jdDeltaT = jd;
    is.rDeltaT = swe_deltat(jd);
  }
  return jd + (us.rDeltaT == rInvalid ? is.rDeltaT : us.rDeltaT/86400.0);
}

flag FSwissPlanet(int ind, real jd, int indCent,
  real *obj, real *objalt, real *dir, real *dist, real *diralt, real *dirlen)
{
  int nRet, ix;
  SWISSSPEC ss;
  double jde, xx[6], xnasc[6], xndsc[6], xperi[6], xaphe[6], *px;
  char serr[AS_MAXCH], szErr[AS_MAXCH + cchSzDef];

  SwissEnsurePath();

  // What the object is to Swiss, and how the settings want it computed.
  if (!FSwissPlanetSpec(ind, indCent, &ss))
    return fFalse;
  if (ss.iflag & SEFLG_TOPOCTR)
    swe_set_topo(ss.topoLon, ss.topoLat, ss.topoElv);

  // Compute position of planet or node/helion.
  jde = RJdeSwiss(jd);
  // "-Ys", the solar system plane: A.8's plane 2 is this program's own
  // arithmetic now, so Swiss is asked TROPICALLY in the mean ecliptic of
  // J2000 and ApplySidPlaneLocal() does the plane below. Swiss's own
  // SE_SIDBIT_SSY_PLANE puts the zodiac's zero point about 31.5" from where
  // the zodiac names: it carries the equinox of t0 onto the plane and walks
  // the ayanamsa there instead of carrying the zero point's own DIRECTION.
  // The server stopped delegating it on 2026-09-18 and this is the
  // application catching up, so the two agree again.
  //
  // THE FLAGS THIS FUNCTION CALLS WITH ARE NOT THE FLAGS GetSwissFlags()
  // REPORTS, and that separation is load-bearing. ephswiss.h maps those same
  // flags BACK into a protocol profile for the Ephemeris Server backend, so
  // clearing SEFLG_SIDEREAL there told the server the chart was tropical --
  // the server then answered 24.7 degrees away, which is the ayanamsa, and
  // the suite's server-versus-local leg caught it at once. GetSwissFlags()
  // says what the CHART is; this says how to get it out of Swiss.
  int32 iflagCall = ss.iflag;
  if (us.fSidereal && us.fSidereal2)
    iflagCall = (iflagCall & ~(int32)SEFLG_SIDEREAL) | SEFLG_J2000 |
      SEFLG_NONUT;
  if (ss.nPnt == 0) {
    do {
      if (ss.iobjCent < 0)
        // Normal geocentric or heliocentric position.
        nRet = swe_calc(jde, ss.iobj, iflagCall, xx, serr);
      else
        // Alternate position orbiting an unusual central object.
        nRet = swe_calc_pctr(jde, ss.iobj, ss.iobjCent, iflagCall, xx, serr);
    } while (FSwissJplMissed(nRet, &iflagCall));
    if (nRet >= 0 && (nRet & grfSwissEph) != (iflagCall & grfSwissEph))
      fSwissEphSubstituted = fTrue;
    // A body's rates are differenced from the positions we report, like a
    // mean point's below. Swiss's speed is the rate of a less-corrected
    // quantity than the apparent position it returns: a topocentric Moon's
    // longitude rate missed its own positions by 6.6e-3 deg/day, and a
    // Uranian's distance rate by 1.3e-4 AU/day (registry 2.6-2.8;
    // CLIENT_SERVER_REVIEW.md C1b). 3.5a defines a rate as the derivative
    // of the answered coordinates, and astrolog-ephd does the same with
    // the same header, so the two stay bit-identical.
    if (nRet >= 0 && (ss.iflag & SEFLG_SPEED)) {
      CALCRATECTX crc;
      crc.jde = jde; crc.pss = &ss; crc.iflagCall = iflagCall;
      EphNodRateDiff(&FCalcRatePointLocal, &crc, xx,
        (iflagCall & SEFLG_RADIANS) != 0, (iflagCall & SEFLG_XYZ) != 0);
    }
  } else {
    // Standard case to get node or apsis position. A node under "-Ys" is
    // asked OF DATE and rotated, never with SEFLG_J2000 -- Swiss handed a
    // fixed frame answers a third point, neither the node of date expressed
    // in J2000 nor the node against the J2000 ecliptic. 3.5a: a node lies on
    // the mean ecliptic of date and the frame only says what to express it
    // in. RotateNodeToFixedFrame() is the same routine the server uses.
    int32 iflagNode = iflagCall;
    flag fRotNode = (iflagCall & SEFLG_J2000) != 0;
    if (fRotNode)
      iflagNode = (iflagCall & ~(int32)(SEFLG_J2000 | SEFLG_ICRS)) |
        SEFLG_NONUT;
    do
      nRet = swe_nod_aps(jde, ss.iobj, iflagNode, ss.nNodMethod,
        xnasc, xndsc, xperi, xaphe, serr);
    while (FSwissJplMissed(nRet, &iflagNode));
    switch (ss.nPnt) {
    case 1:  px = xnasc; break;  // North node
    case 2:  px = xndsc; break;  // South node
    case 3:  px = xperi; break;  // Perihelion point
    default: px = xaphe; break;  // Aphelion point
    }
    for (ix = 0; ix < 6; ix++)
      xx[ix] = px[ix];
    if (nRet >= 0 && fRotNode)
      RotateNodeToFixedFrame(jde, iflagCall, xx);
    // A MEAN point's rates are differenced from the point we report, because
    // the ones Swiss hands back are not rates: the latitude-rate slot holds
    // the latitude, and the longitude rate is missing the geocentric
    // re-centring's own rate. ephsrv/ephnodrate.h has the measurements and
    // the stencil; astrolog-ephd calls the same routine with the same
    // constants, which is the point of it being a header.
    // Every method since 2026-09-29, as the server does: an osculating
    // point's own rates missed topocentrically by up to 1.01e-4 deg/day.
    if (nRet >= 0 && (ss.iflag & SEFLG_SPEED)) {
      NODRATECTX nrc;
      nrc.jde = jde; nrc.pss = &ss;
      nrc.iflagNode = iflagNode; nrc.iflagCall = iflagCall;
      nrc.fRotNode = fRotNode;
      EphNodRateDiff(&FNodRatePointLocal, &nrc, xx,
        (iflagCall & SEFLG_RADIANS) != 0, (iflagCall & SEFLG_XYZ) != 0);
    }
  }

  // Clean up and return position.
  if (nRet < 0) {
    if (!FEphKeepSwissErr(serr) && !is.fNoEphFile) {
      is.fNoEphFile = fTrue;
#ifdef WIN
      sprintf2(S(szErr),
        "Swiss Ephemeris returned the following error:\n\n%s", serr);
#else
      sprintf2(S(szErr), "%s", serr);
#endif
      EphSay(szErr);
    }
    return fFalse;
  }
  // The solar system plane, this program's own arithmetic since the zodiac's
  // zero point is a DIRECTION. Applied to xx before the lines below, so the
  // longitude, the latitude and all three rates go through one rotation and
  // the existing return arithmetic is untouched: *obj still subtracts is.rSid
  // for ComputeEphem to add back, and the user's zodiac offsets still ride on
  // top of whatever the zodiac produced.
  if (us.fSidereal && us.fSidereal2)
    ApplySidPlaneLocal(xx);
  *obj    = xx[0] - is.rSid + (us.fSidereal ? us.rZodiacOffset : 0.0) +
    us.rZodiacOffsetAll;
  *objalt = xx[1];
  *dist   = xx[2];
  *dir    = xx[3];
  *diralt = xx[4];
  *dirlen = xx[5];
  return fTrue;
}


// Compute house cusps and related variables like the Ascendant. Given a
// Julian Day time, location, and house system, call Swiss Ephemeris to
// compute them. This is similar to FSwissPlanet() in that it knows about
// and translates between Astrolog and Swiss Ephemeris defintions.

void SwissHouse(real jd, real lon, real lat, int housesystem, real *asc,
  real *mc, real *ra, real *vtx, real *ep, real *ob, real *off, real *nut)
{
  double cusp[cSign+1], ascmc[11], cuspr[cSign+1], ascmcr[11], rSid;
  int i;
  char serr[AS_MAXCH], ch;

  // Houses need no ephemeris file, but the Delta-T below does: the
  // library reads its tidal acceleration from the moon file's DE number,
  // and with no file open it falls through to SE_TIDAL_DEFAULT (DE431)
  // instead of the file's own (DE441 in the bundled ephem/). The two
  // terms are tidal accelerations in arcsec/cy^2 and differ by 0.136,
  // whose Delta-T consequence at 1900 is 0.037 s -- the correction goes
  // as the square of the offset from 1955, so the two figures are not
  // seconds and do not subtract to give it.
  //
  // This was the one Delta-T site of the four that did not ensure the
  // path first. A whole cast does not expose it -- CastChart() reaches
  // the bodies before the houses, and they set the path on their way
  // past -- so what was wrong here is a chart whose cusps come through
  // SwissHouse() directly: computed on the wrong tidal term, and
  // silently, since no oracle leg compares a cusp against the library.
  SwissEnsurePath();

  // Translate Astrolog house index to Swiss Ephemeris house character.
  // Don't do hsWhole houses ('W') yet, until after is.rSid computed.
  switch (housesystem) {
  case hsPlacidus:      ch = 'P'; break;
  case hsKoch:          ch = 'K'; break;
  case hsEqual:         ch = 'E'; break;
  case hsCampanus:      ch = 'C'; break;
  case hsMeridian:      ch = 'X'; break;
  case hsRegiomontanus: ch = 'R'; break;
  case hsPorphyry:      ch = 'O'; break;
  case hsMorinus:       ch = 'M'; break;
  case hsTopocentric:   ch = 'T'; break;
  case hsAlcabitius:    ch = 'B'; break;
  case hsKrusinski:     ch = 'U'; break;
  case hsSineRatio:     ch = 'Q'; break;
  case hsSineDelta:     ch = 'L'; break;
  case hsVedic:         ch = 'V'; break;
  case hsSripati:       ch = 'S'; break;
  case hsHorizon:       ch = 'H'; break;
  case hsAPC:           ch = 'Y'; break;
  case hsCarter:        ch = 'F'; break;
  case hsSunshine:      ch = 'I'; break;
  case hsSavardA:       ch = 'J'; break;
  default:              ch = 'A'; break;
  }
  jd = JulianDayFromTime(jd);
  if (jd != is.jdDeltaT) {
    is.jdDeltaT = jd;
    is.rDeltaT = swe_deltat(jd);
  }
  lon = -lon;

  // The following is largely copied from swe_houses().
  double armc, eps, nutlo[2];
  double tjde = jd +
    (us.rDeltaT == rInvalid ? is.rDeltaT : us.rDeltaT/86400.0);

  eps = swi_epsiln(tjde, 0) * RADTODEG;
  swi_nutation(tjde, 0, nutlo);
  for (i = 0; i < 2; i++)
    nutlo[i] *= RADTODEG;
  armc = lon;
  if (!us.fGeodetic)
    armc += swe_degnorm(swe_sidtime0(jd + (us.rDeltaT == rInvalid ? 0.0 :
      us.rDeltaT/86400.0 - is.rDeltaT), eps + nutlo[1], nutlo[0]) * 15.0);
  if (ch == 'I') {
    // Need Sun declination for Sunshine houses.
    int flags = SEFLG_SPEED | SEFLG_EQUATORIAL;
    double xp[6];
    swe_calc_ut(jd, SE_SUN, flags, xp, NULL);
    ascmc[9] = xp[1];
  }
  if (swe_houses_armc_ex2(armc, lat, eps + nutlo[1], ch, cusp, ascmc,
    cuspr, ascmcr, serr))
    housesystem = hsPorphyry;

  // Fill out return parameters for cusp array, Ascendant, etc.
  *off = -swe_get_ayanamsa(tjde);
  is.rSid = (us.fSidereal ? *off + us.rZodiacOffset : 0.0) +
    us.rZodiacOffsetAll;
  rSid = us.fSidereal ? is.rSid - nutlo[0] : is.rSid;
  *asc = Mod(ascmc[SE_ASC]    + rSid);
  *mc  = Mod(ascmc[SE_MC]     + rSid);
  *ra  = Mod(ascmc[SE_ARMC]   + rSid);
  *vtx = Mod(ascmc[SE_VERTEX] + rSid);
  *ep  = Mod(ascmc[SE_EQUASC] + rSid);
  *ob  = eps;
  *nut = nutlo[0];
  for (i = 1; i <= cSign; i++) {
    chouse[i] = Mod(cusp[i] + rSid);
    ret[cuspLo-1+i] = cuspr[i];
  }
  ret[oFor] = ascmcr[SE_ASC];
  ret[oVtx] = ascmcr[SE_VERTEX];
  ret[oEP]  = ascmcr[SE_EQUASC];
  if (!us.fHouseAngle) {
    ret[oAsc] = ret[oDes] = ascmcr[SE_ASC];
    ret[oMC]  = ret[oNad] = ascmcr[SE_MC];
  }

  // Want generic MC. Undo if house system flipped it 180 degrees.
  if ((housesystem == hsCampanus || housesystem == hsRegiomontanus ||
    housesystem == hsTopocentric || housesystem == hsAPC ||
    housesystem == hsSunshine || housesystem == hsSavardA) &&
    MinDifference(*mc, *asc) < 0.0)
    *mc = Mod(*mc + rDegHalf);

  // Have Astrolog compute the houses if Swiss Ephemeris didn't do so.
  if (ch == 'A')
    ComputeHouses(housesystem);
  else {
    is.nHouseSystem = housesystem;
    FEnsureHousePartition(housesystem);
  }
}


// Return the true obliquity of the ecliptic (mean obliquity plus nutation in
// obliquity) at a Julian day, computed exactly as SwissHouse() computes the
// value it casts houses with. SwissHouse()'s own "ob" output is the MEAN
// obliquity, so it can't be used to put a point into the same frame as the
// houses it returns.

real RObliquityTrue(real jd)
{
  double nutlo[2], tjde;

  tjde = jd + (us.rDeltaT == rInvalid ? swe_deltat(jd) : us.rDeltaT/86400.0);
  swi_nutation(tjde, 0, nutlo);
  return swi_epsiln(tjde, 0) * RADTODEG + nutlo[1] * RADTODEG;
}


CONST char *szStarNameSwiss[cStar+1] = {"",
  "", "", "Rigil Kentaurus", "", "", "", "", "", "", "",
  "", "", "", "", "", "", "", "", "", ",beCru",
  "", "", "", "", "", "", "", "", "", "",
  "", "", "", "Kaus Australis", "", "", "", "", "", "",
  "", "", "", "", "", "", ",M31", ",ze-1Ret", ",SgrA*", ",GA"};

// Resolve the Swiss Ephemeris name of star istar: Astrolog's name, the
// few translations szStarNameSwiss[] carries, or the user's own custom
// name. The same translation SwissComputeStars() has always done, split
// out so the query build and the brightness pass share it.

// A name that sefstars.txt and Ephemeris Prometheia give to two different
// stars ("Marfak" is mu Cas to one, alpha Per to the other) goes out as the
// file's designation, ",muCas", which means one star to every source.

static void FSwissStarName(int istar, char *sz)
{
  char szT[cchSzMax], serr[AS_MAXCH], *pch;
  double xx[6];
  real rRA = 0.0, rDec = 0.0;

  if (!FSzSet(szStarCustom[istar])) {
    if (*szStarNameSwiss[istar])
      sprintf2(sz, cchSzDef, "%s", szStarNameSwiss[istar]);
    else
      sprintf2(sz, cchSzDef, "%s", szObjName[oNorm+istar]);
  } else {
    sprintf2(sz, cchSzDef, "%s", szStarCustom[istar]);
    sprintf2(S(szT), "%s", sz);
    if (FEphPromStarPlace(sz, &rRA, &rDec) && swe_fixstar2(szT, rJD2000,
      SEFLG_SWIEPH | SEFLG_EQUATORIAL | SEFLG_J2000 | SEFLG_NONUT |
      SEFLG_TRUEPOS | SEFLG_BARYCTR, xx, serr) >= 0 &&
      (pch = strchr(szT, ',')) != NULL &&
      SphDistance(rRA, rDec, xx[0], xx[1]) > 0.25)
      sprintf2(sz, cchSzDef, "%s", pch);
  }
}


// A star's distance in AU by sefstars.txt, for a source that has none for
// it, or the billion AU Swiss gives a star without a parallax.

real RSwissStarDist(CONST char *sz)
{
  char szT[cchSzMax], serr[AS_MAXCH];
  double xx[6];

  SwissEnsurePath();
  sprintf2(S(szT), "%s", sz);
  if (swe_fixstar2(szT, rJD2000, SEFLG_SWIEPH | SEFLG_HELCTR, xx, serr) < 0)
    return 1.0e9;
  return xx[2];
}


// The distance a star's magnitude is for, when Ephemeris Prometheia placed
// it: its own. A brightness scaled between two catalogs' distances is wrong
// by however much they differ, 15 magnitudes for omega Phe.

static void StarDistDefOf(CONST EPHQUERY *pq, int obj, CONST char *sz,
  real *prDist)
{
  real r = 0.0;
  int i;

  for (i = 0; i < pq->cobj && pq->rgobj[i] != obj; i++)
    ;
  if (i < pq->cobj && pq->rgisrc[i] != ephSrcNone &&
    pq->rgisrc[i] == IEphSrcFromKey("prometheia") &&
    FEphPromStarData(sz, NULL, 0, NULL, &r) && r > 0.0)
    *prDist = r;
}


// One star's position through the Swiss Ephemeris: the FSwissPlanet()
// analogue for the fixed stars, and what the registry's Swiss source
// runs for a star row. The caller hands the RESOLVED Swiss Ephemeris
// name (the translation above is host data, not source mapping); the
// flags are GetSwissFlags()'s plus the centre bits, exactly as
// SwissComputeStars() and SwissComputeStar() have always built them.
// The six written to rg[] are the entry point's own values, unwritten
// when the star failed -- swe_fixstar2()'s contract with its caller's
// array, which is what makes a failed star keep the previous star's
// coordinates, as it always has.

// How a fixed star is computed, as a spec, so that the local call and any
// other source asking for the same star ask the same question. There is
// one expression for it and both read it -- ephreq.h turns this into the
// version 4 profile a server is sent, and before it existed that profile
// was a DEFAULT one: every sidereal, heliocentric, no-nutation and
// true-position setting was silently dropped on the way to the server,
// and the answer claimed as this row's (phase 8 review, D2).

void SwissStarSpec(SWISSSPEC *pss)
{
  ClearB((pbyte)pss, sizeof(SWISSSPEC));
  pss->iobj = -1;        // a star is named, not numbered
  pss->iobjCent = -1;
  pss->nSidMode = !us.fSidereal2 ? SE_SIDM_FAGAN_BRADLEY : SE_SIDBIT_SSY_PLANE;
  pss->iflag = GetSwissFlags();
  if (us.objCenter != oEar)
    pss->iflag |= (us.fBarycenter ? SEFLG_BARYCTR : SEFLG_HELCTR);
}


// What EphNodRateDiff() needs to re-ask for the same star at an offset
// instant: the row's own call, orbit correction included, with the flags the
// row was computed with. astrolog-ephd's FSrvStarRatePoint() is the twin and
// the two must ask Swiss the same question at the same instants.
typedef struct {
  double jd;
  int32 iflag;
  char szStar[SE_MAX_STNAME * 2];
} STARRATECTX;

static int FStarRatePointLocal(void *pv, double dj, double *xx)
{
  STARRATECTX *p = (STARRATECTX *)pv;
  char sz[SE_MAX_STNAME * 2], serr[AS_MAXCH];
  // Positions only, as for a body: FCalcRatePointLocal() has the reason.
  const int32 iflag = p->iflag & ~(int32)SEFLG_SPEED;

  // swe_fixstar2() rewrites the name it is handed, so each point gets a copy.
  sprintf2(S(sz), "%s", p->szStar);
  if (swe_fixstar2(sz, p->jd + dj, iflag, xx, serr) < 0)
    return fFalse;
  return FEphStarOrbCall(sz, p->jd + dj, iflag, xx);
}


flag FSwissStar(char *sz, real jd, real *rg)
{
  char serr[AS_MAXCH];
  int32 iflag;
  int nRet;
  SWISSSPEC ss;

  SwissEnsurePath();
  // jd is UT, as it is for a planet, and Swiss wants TT. This function used to
  // hand the UT day straight to swe_fixstar2(), so every star was placed delta
  // T early: 57 s in 1990. The server converts, so it disagreed with the
  // application by exactly a star's motion over delta T on every star -- about
  // 1e-4 arcsec now, and a few thousandths of an arcsec at the ends of the
  // ephemeris. Small, and still wrong.
  jd = RJdeSwiss(jd);
  SwissStarSpec(&ss);
  iflag = ss.iflag;
  // "-Ys", the solar system plane, EXACTLY AS FSwissPlanet() does it: A.8's
  // plane 2 is this program's own arithmetic since registry 4.1, so Swiss is
  // asked tropically in the mean ecliptic of J2000 and ApplySidPlaneLocal()
  // does the plane below.
  //
  // THE STARS WERE NOT GETTING THAT FIX. This function passed SEFLG_SIDEREAL
  // with the sid mode set to SE_SIDBIT_SSY_PLANE straight through, so Swiss
  // computed the plane and Swiss's plane-2 origin is the one 4.1 exists to
  // remove -- while every planet in the same chart went the other way. The two
  // disagreed by 31.469 arcsec on Aldebaran at J2000, IN LONGITUDE ONLY, the
  // latitude identical to the last digit, which is the signature of a zero
  // point and not of a plane. A chart is supposed to be internally consistent
  // before it is anything else.
  //
  // Nothing saw it because nothing compared a star with a planet: the suite's
  // server-versus-local leg asks about bodies, the numeric oracle asks Swiss
  // the same question this asked, so it agreed, and the server's golden gate
  // had no star legs at all.
  if (us.fSidereal && us.fSidereal2)
    iflag = (iflag & ~(int32)SEFLG_SIDEREAL) | SEFLG_J2000 | SEFLG_NONUT;
  // swe_fixstar2() rewrites the name to the star's canonical form in
  // place, and the callers read it back -- that rewrite IS the display
  // name of a star enumerated by number -- so the caller's own buffer
  // is handed on, not a copy.
  do
    nRet = swe_fixstar2(sz, jd, iflag, rg, serr);
  while (FSwissJplMissed(nRet, &iflag));
  if (nRet < 0)
    return fFalse;
  // Registry 2.4: the four stars whose photocentre swings around an
  // unseen companion, which a catalogue's linear proper motion cannot
  // follow. The server does this at its own Swiss call, out of the same
  // header, so the application and astrolog-ephd cannot drift -- and, like
  // the server, BEFORE the plane below, so the offset goes through the same
  // one rotation the star does.
  if (!FEphStarOrbCall(sz, jd, iflag, rg))
    return fFalse;
  // The rates are differenced from the positions answered, as a body's are
  // (registry 2.11a, 2.12, 4.4a): Swiss's own star rate is an analytic one
  // that misses its own positions by up to 3.4%. Before the plane, so the
  // rates take the same rotation the positions do. A stencil point that
  // will not compute leaves Swiss's rates on the row.
  if (iflag & SEFLG_SPEED) {
    STARRATECTX src;
    src.jd = jd; src.iflag = iflag;
    sprintf2(S(src.szStar), "%s", sz);
    EphNodRateDiff(&FStarRatePointLocal, &src, rg,
      (iflag & SEFLG_RADIANS) != 0, (iflag & SEFLG_XYZ) != 0);
  }
  if (us.fSidereal && us.fSidereal2)
    ApplySidPlaneLocal(rg);
  return fTrue;
}


// Compute fixed star locations. Given a time, call Swiss Ephemeris to
// compute them. This is similar to FSwissPlanet() in that it knows about
// and translates between Astrolog and Swiss Ephemeris defintions.

void SwissComputeStars(real jd, flag fInitBright)
{
  char sz[cchSzDef], serr[AS_MAXCH], rgszName[cStar + 1][cchSzDef];
  int i, iflag;
  double xx[6], mag;
  real rDist;
  EPHQUERY eqs;

  SwissEnsurePath();
  if (!fInitBright) {
    // The cast's star questions go through the registry (section 4.1):
    // one query, every star the loop below will read, in loop order,
    // each with its resolved name. FSwissStar() makes the same
    // swe_fixstar2() calls in the same order inside the submit; the
    // rows come back raw, and the post-processing below is unchanged.
    // The brightness initialization beside it keeps its own call: its
    // instant and flags are fixed calibration constants, not a cast
    // question.
    jd = JulianDayFromTime(jd);
    EphQueryInit(&eqs, jd);
    for (i = 1; i <= cStar; i++) {
      if (!(!ignore[oNorm+i] || us.objCenter == oNorm+i))
        continue;
      FSwissStarName(i, rgszName[i]);
      FEphQueryAdd(&eqs, oNorm + i, 0, 0, rgszName[i]);
    }
    if (eqs.cobj > 0)
      FEphSubmitSide(&eqs);
  } else {
    jd = rJD2000;
    iflag = SEFLG_SPEED | SEFLG_SWIEPH | SEFLG_HELCTR;
  }
  for (i = 1; i <= cStar; i++) {
    if (!(fInitBright || !ignore[oNorm+i] || us.objCenter == oNorm+i))
      continue;

    // In most cases Astrolog's star name is the same as Swiss Ephemeris,
    // however for a few stars need to translate to a different string.
    FSwissStarName(i, sz);

    // Compute the star location or get the star's brightness. The
    // brightness pass asks the entry point directly; the position pass
    // reads its row, which writes the six only on success -- a failed
    // star leaves the previous star's six standing, as always.
    if (!fInitBright)
      FEphReadRaw(&eqs, oNorm + i, xx);
    else
      swe_fixstar2(sz, jd, iflag, xx, serr);
    if (!fInitBright) {
      planet[oNorm+i] = Mod(xx[0] + (us.fSidereal ? us.rZodiacOffset : 0.0) +
        us.rZodiacOffsetAll);
      planetalt[oNorm+i] = xx[1];
      ret[oNorm+i] = xx[3];
      if (!us.fSidereal && us.fVelocity)
        ret[oNorm+i] /= rDegMax/25765.0/rDayInYear;
      SphToRec(xx[2], planet[oNorm+i], planetalt[oNorm+i],
        &space[oNorm+i].x, &space[oNorm+i].y, &space[oNorm+i].z);
      rDist = rStarBrightDistDef[i];
      if (us.fStarMagDist)
        StarDistDefOf(&eqs, oNorm + i, sz, &rDist);
      if (us.fStarMagDist && rStarBrightDef[i] != rStarNot && rDist > 0.0)
        rStarBright[i] = RStarBright(rStarBrightDef[i], rDist,
          us.fStarMagAbs ? 10.0 * rPCToAU : xx[2]);
      else
        rStarBright[i] = rStarBrightDef[i];
      if (rgobjset[starLo].kolor >= cColor2)
        kObjA[oNorm+i] = KStarA(rStarBright[i]);
    } else {
      // A star only Ephemeris Prometheia knows gets its brightness there.
      // One nothing knows has none, rather than that of magnitude zero.
      rStarBrightDistDef[i] = xx[2];
      if (swe_fixstar2_mag(sz, &mag, serr) < 0 &&
        !FEphPromStarData(sz, NULL, 0, &mag, &rStarBrightDistDef[i])) {
        mag = rStarNot;
        rStarBrightDistDef[i] = 0.0;
      }
      rStarBrightDef[i] = rStarBright[i] = mag;
    }
  }
}


// Compute one fixed star location. Given a star index and time, call Swiss
// Ephemeris to compute it. This is similar to SwissComputeStars().

flag SwissComputeStar(real jd, ES *pes)
{
  char serr[AS_MAXCH], *pch, *pchT, chT;
  int isz = 0, i;
  double xx[6], dist1 = 0.0, dist2 = 0.0;
  EPHQUERY eqs;
  static real lonPrev = 0.0, latPrev = 0.0;
  static int istar = 1;

  // Calling with empty parameters means initialize to first star.
  if (pes == NULL) {
    istar = 1;
#ifdef GRAPH
    if (gi.rges != NULL)
      ClearB((pbyte)gi.rges, sizeof(ES) * gi.cStarsLin);
#endif
    return fTrue;
  }

  // The position question goes through the registry (section 4.1), one
  // query per star; FSwissStar() makes the same call with the same
  // flags. The brightness-distance calibration beside it -- a fixed
  // instant and fixed flags, not a cast question -- and the magnitude
  // lookup keep their direct calls.
  jd = JulianDayFromTime(jd);

  for (;;) {
  sprintf2(S(pes->sz), "%d", istar);

  // Compute the star coordinates and get the star's brightness.
  if (us.fStarMagDist) {
    if (swe_fixstar2(pes->sz, rJD2000,
      SEFLG_SPEED | SEFLG_SWIEPH | SEFLG_HELCTR, xx, serr) < 0)
      return fFalse;
    dist1 = xx[2];
  }
  EphQueryInit(&eqs, jd);
  FEphQueryAdd(&eqs, istar, 0, 0, pes->sz);
  FEphSubmitSide(&eqs);
  if (!FEphReadRaw(&eqs, istar, xx))
    return fFalse;
  StarDistDefOf(&eqs, istar, pes->sz, &dist1);
  pes->lon = Mod(xx[0] + (us.fSidereal ? us.rZodiacOffset : 0.0) +
    us.rZodiacOffsetAll);
  pes->lat = xx[1];
  if (us.fStarMagDist)
    dist2 = xx[2];
  pes->dir = xx[3];

  // Store star data.
  SphToRec(xx[2], pes->lon, pes->lat, &pes->pt.x, &pes->pt.y, &pes->pt.z);
  if (us.objCenter > oSun) {
    pes->pt.x += space[oSun].x;
    pes->pt.y += space[oSun].y;
    pes->pt.z += space[oSun].z;
    RecToSph3(pes->pt.x, pes->pt.y, pes->pt.z, &pes->lon, &pes->lat);
    if (us.fStarMagDist)
      dist2 = PtLen(pes->pt);
  }
  if (swe_fixstar2_mag(pes->sz, &pes->mag, serr) < 0)
    return fFalse;
  if (pes->mag == 0.0)
    pes->mag = rStarNot;
  else if (us.fStarMagDist && pes->mag != rStarNot)
    pes->mag = RStarBright(pes->mag, dist1,
      us.fStarMagAbs ? 10.0 * rPCToAU : dist2);

  // Adjust star coordinates if needed.
  if (us.rHarmonic != 1.0)
    pes->lon = Mod(pes->lon * us.rHarmonic);
  if (us.fDecan)
    pes->lon = Decan(pes->lon);
  if (us.nDwad > 0)
    for (i = 0; i < us.nDwad; i++)
      pes->lon = Dwad(pes->lon);
  if (us.fNavamsa)
    pes->lon = Navamsa(pes->lon);

  // Skip over effectively duplicate stars, or non-stars.
  istar++;
  if ((pes->lon == lonPrev && pes->lat == latPrev) ||
    (pes->mag == rStarNot && !us.fGraphAll))
    continue;
  lonPrev = pes->lon; latPrev = pes->lat;

#ifdef EXPRESS
  // Skip current star if AstroExpression says to do so.
  if (!us.fExpOff && FSzSet(us.szExpStar)) {
    ExpSetN(iLetterV, istar);
    ExpSetR(iLetterW, pes->lon);
    ExpSetR(iLetterX, pes->lat);
    ExpSetR(iLetterY, pes->dir);
    ExpSetR(iLetterZ, pes->mag);
    if (!NParseExpression(us.szExpStar))
      continue;
    pes->lon = Mod(RExpGet(iLetterW));
    pes->lat = RExpGet(iLetterX);
    pes->dir = RExpGet(iLetterY);
    pes->mag = RExpGet(iLetterZ);
  }
#endif

  // Parse star name.
  pes->pchNam = pes->sz;
  for (pch = pes->sz; *pch && *pch != ','; pch++)
    ;
  if (*pch == ',') {
    *pch++ = chNull;
    pes->pchDes = pch;
    pes->pchBest = *pes->pchNam ? pes->pchNam : pes->pchDes;
  } else {
    pes->pchDes = (char *)"";
    pes->pchBest = pes->pchNam;
  }

  // Check for if should do anything special with this star?
  if (FSzSet(us.szStarsList) &&
    ((*pes->pchDes && SzInList(pes->pchDes, us.szStarsList, NULL) != NULL) ||
    (*pes->pchNam && SzInList(pes->pchNam, us.szStarsList, NULL) != NULL)) !=
    us.fStarsList)
    continue;
  pes->ki = kDefault;
  if (FSzSet(us.szStarsColor)) {
    pch = (char *)SzInList(pes->pchBest, us.szStarsColor, NULL);
    if (FSzSet(pch)) {
      for (pchT = pch; *pchT && *pchT != chSep && *pchT != chSep2; pchT++)
        ;
      chT = *pchT; *pchT = chNull;
      pes->ki = NParseSz(pch, pmColor);
      *pchT = chT;
    }
  }
#ifdef GRAPH
  if (FSzSet(gs.szStarsLin)) {
    pch = (char *)SzInList(pes->pchBest, gs.szStarsLin, &isz);
    if (isz >= 0)
      gi.rges[isz] = *pes;
  }
#endif
  // Falling off the end here means the star passed every filter, so it is
  // the one to hand back. The "return" has to be INSIDE the loop: with it
  // after the closing brace, a good star looped instead of returning, and
  // the only ways out left were the three "return fFalse" paths above --
  // so the first call ran to the end of sefstars.txt and reported
  // failure. Measured as "-XG -XU" drawing exactly the ink "-XG" alone
  // draws, i.e. no stars at all.
  return fTrue;
  }
}


// Sort the ES array is.rgesSort[0..ces-1] by the star sort mode in
// us.nStarSort. fStar means use pchBest for name comparison (stars, whose
// display name may be the description rather than the catalog name) and
// include the 'b' (brightness) case; asteroids use sz for names and have
// no brightness. The 'z', 'l', and 'v' cases are identical for both.
//
// The two callers — SwissComputeStarSort and SwissComputeAsteroidSort —
// had the same insertion sort with this dispatch inlined; this is the one
// copy.

static void SortESArray(int ces, flag fStar)
{
  ES es;
  int i, j;

  for (i = 1; i < ces; i++) {
    j = i-1;

    // Compare names for -Un switch.
    if (us.nStarSort == 'n') while (j >= 0 && NCompareSz(
      is.rgesSort[j].sz + (fStar ? (time_t)is.rgesSort[j].pchBest : 0),
      is.rgesSort[j+1].sz + (fStar ? (time_t)is.rgesSort[j+1].pchBest : 0)) > 0) {
      SwapTemp(is.rgesSort[j], is.rgesSort[j+1], es);
      j--;

    // Compare brightnesses for -Ub switch (stars only).
    } else if (fStar && us.nStarSort == 'b') while (j >= 0 &&
      is.rgesSort[j].mag > is.rgesSort[j+1].mag) {
      SwapTemp(is.rgesSort[j], is.rgesSort[j+1], es);
      j--;

    // Compare zodiac locations for -Uz switch.
    } else if (us.nStarSort == 'z') while (j >= 0 &&
      is.rgesSort[j].lon > is.rgesSort[j+1].lon) {
      SwapTemp(is.rgesSort[j], is.rgesSort[j+1], es);
      j--;

    // Compare latitudes for -Ul switch.
    } else if (us.nStarSort == 'l') while (j >= 0 &&
      is.rgesSort[j].lat > is.rgesSort[j+1].lat) {
      SwapTemp(is.rgesSort[j], is.rgesSort[j+1], es);
      j--;

    // Compare velocities for -Uv switch.
    } else if (us.nStarSort == 'v') while (j >= 0 &&
      is.rgesSort[j].dir > is.rgesSort[j+1].dir) {
      SwapTemp(is.rgesSort[j], is.rgesSort[j+1], es);
      j--;
    }
  }
}


// Like SwissComputeStar(), but potentially apply the star sorting method to
// the order stars are returned.

// Cap on the sorted star enumeration. The shipped sefstars.txt holds 1360
// stars; at the old literal 1500 a catalogue grown by ~140 would have been
// silently truncated from every sorted listing (-Un, -Ub, ...) while the
// unsorted one still showed them. 2000 leaves the same headroom again.
#define cStarSortMax 2000

flag SwissComputeStarSort(real jd, ES *pes)
{
  static int ces = 0, istar = 0;
  int i;
  ES *pes2;

  // Simple cases when not sorting or when sorted list has been created.
  if (us.nStarSort <= 0)
    return SwissComputeStar(jd, pes);
  if (pes != NULL) {
    if (istar >= ces)
      return fFalse;
    *pes = is.rgesSort[istar];
    istar++;
    return fTrue;
  }

  // Allocate list and put all stars within it.
  ces = cStarSortMax;
  if (ces > is.cesSort) {
    if (is.rgesSort != NULL)
      DeallocateP(is.rgesSort);
    is.rgesSort = RgAllocate(ces, ES, "star sort");
    if (is.rgesSort == NULL)
      return fFalse;
    is.cesSort = ces;
  }
  SwissComputeStar(jd, pes);
  for (i = 0; i < cStarSortMax && SwissComputeStar(jd, &is.rgesSort[i]); i++)
    ;
  ces = i;
  istar = 0;

  // Temporarily convert pointers to offsets, since sorting may move them.
  for (i = 0; i < ces; i++) {
    pes2 = &is.rgesSort[i];
    pes2->pchNam = (char *)(pes2->pchNam - pes2->sz);
    if (*pes2->pchDes)
      pes2->pchDes = (char *)(pes2->pchDes - pes2->sz);
    pes2->pchBest = (char *)(pes2->pchBest - pes2->sz);
  }
  SortESArray(ces, fTrue);
  for (i = 0; i < ces; i++) {
    pes2 = &is.rgesSort[i];
    pes2->pchNam = pes2->sz + (time_t)(pes2->pchNam);
    if (pes2->pchDes < (char *)cchSzDef)
      pes2->pchDes = pes2->sz + (time_t)(pes2->pchDes);
    pes2->pchBest = pes2->sz + (time_t)(pes2->pchBest);
  }
  return fTrue;
}


// Given a star definition string for a star from sefstars.txt, or one that
// Ephemeris Prometheia's own catalog answers to, change that buffer (of
// cchSzMax) to contain that star's human readable name instead.

flag SwissTestStar(char *sz)
{
  char serr[AS_MAXCH], *pch;
  double xx[6];

  SwissEnsurePath();
  if (swe_fixstar2(sz, rJD2000, SEFLG_SPEED, xx, serr) < 0)
    return FEphPromStarData(sz, sz, cchSzMax, NULL, NULL);
  for (pch = sz; *pch && *pch != ','; pch++)
    ;
  if (*pch == ',') {
    // Choose part of string before a comma, else step over starting comma.
    if (pch > sz)
      *pch = chNull;
    else
      for (pch = sz; (*pch = pch[1]); pch++)
        ;
  }
  return fTrue;
}


#ifdef GRAPH
// Compute one asteroid location. Given an asteroid number and time, call
// Swiss Ephemeris to compute it. This is similar to SwissComputeStar().

flag SwissComputeAsteroid(real jd, ES *pes, flag fBack)
{
  int i;
  real r1, r2, r3, r4, r5, r6, rDiff;
  char sz[cchSzDef], *pch, *pchT, chT;
  EPHQUERY eqa;
  static int iast = 1;

  jd = JulianDayFromTime(jd);

  // Calling with empty parameters means initialize to first asteroid.
  for (;;) {
  if (pes == NULL) {
    iast = fBack ? gs.nAstHi : gs.nAstLo;
    return fTrue;
  } else if (iast < Max(gs.nAstLo, 1) || iast > gs.nAstHi)
    return fFalse;

  // Compute the asteroid coordinates. A body with no ephemeris file is
  // SKIPPED, not the end of the range.
  //
  // Returning fFalse here ended the whole enumeration at the first miss,
  // which made "-XE <low> <high>" draw NOTHING whenever the range began
  // at, or reached, a body the ephemeris does not have -- not a partial
  // set, nothing, and the chart came out byte-identical to one drawn with
  // no -XE at all -- invisible by construction, since the option still
  // runs, renders and checksums. tools/inert_option_audit.py exists to
  // catch that.
  //
  // Skipping is also what a user means: "draw asteroids 1 to 100" asks
  // for the ones that exist. The cost is that a range whose bodies are
  // mostly absent now attempts every number in it rather than stopping,
  // so a very wide range is slow rather than instantly empty -- an
  // honest cost for an honest answer, and the range is the user's own.
  // The side call goes through the registry (section 4.1), one query
  // per asteroid; FSwissPlanet() runs inside the submit.
  EphQueryInit(&eqa, jd);
  FEphQueryAdd(&eqa, iast + SE_AST_OFFSET, 0, us.objCenter, NULL);
  FEphSubmitSide(&eqa);
  if (!FEphRead(&eqa, iast + SE_AST_OFFSET, &r1, &r2, &r3, &r4, &r5, &r6)) {
    iast += (fBack ? -1 : 1);
    continue;
  }
  pes->lon = Mod(r1 + is.rSid);
  pes->lat = r2;
  pes->dir = r3;
  SphToRec(r4, pes->lon, pes->lat, &pes->pt.x, &pes->pt.y, &pes->pt.z);
  if (us.objCenter > oSun) {
    pes->pt.x += space[oSun].x;
    pes->pt.y += space[oSun].y;
    pes->pt.z += space[oSun].z;
    RecToSph3(pes->pt.x, pes->pt.y, pes->pt.z, &pes->lon, &pes->lat);
  }

  // Adjust asteroid coordinates if needed.
  if (us.rHarmonic != 1.0)
    pes->lon = Mod(pes->lon * us.rHarmonic);
  if (us.fDecan)
    pes->lon = Decan(pes->lon);
  if (us.nDwad > 0)
    for (i = 0; i < us.nDwad; i++)
      pes->lon = Dwad(pes->lon);
  if (us.fNavamsa)
    pes->lon = Navamsa(pes->lon);

#ifdef EXPRESS
  // Skip current asteroid if AstroExpression says to do so.
  if (!us.fExpOff && FSzSet(us.szExpAst)) {
    ExpSetN(iLetterW, iast);
    ExpSetR(iLetterX, pes->lon);
    ExpSetR(iLetterY, pes->lat);
    ExpSetR(iLetterZ, pes->dir);
    if (!NParseExpression(us.szExpAst)) {
      iast += (fBack ? -1 : 1);
      continue;
    }
    pes->lon = Mod(RExpGet(iLetterX));
    pes->lat = RExpGet(iLetterY);
    pes->dir = RExpGet(iLetterZ);
  }
#endif

  // The body's own number, which is NOT the caller's loop counter: this
  // enumeration skips a body with no ephemeris file, and the sorted form
  // returns them in magnitude or name order, so a counter drifts the
  // moment either happens.
  pes->nAst = iast;

  // The dates its ephemeris file covers, for -XE with =XPv. Read now, while
  // the file open is this asteroid's, and only when a Swiss source answered:
  // another source opens no file, so what Swiss has open then is some other
  // body's, or nothing.
  pes->jdLo = pes->jdHi = rInvalid;
  if (FEqSz(eqa.rgrow[0].szSrc, "swiss") ||
    FEqSz(eqa.rgrow[0].szSrc, "moshier") || FEqSz(eqa.rgrow[0].szSrc, "jpl"))
    SwissGetFileData(&pes->jdLo, &pes->jdHi);

  // Determine asteroid display name.
  pch = pes->sz;
  *pch = chNull;
  if (FOdd(gs.nAstLabel))
    sprintf2(SO(pch, pes->sz), "%d", iast);
  if (gs.nAstLabel >= 3) {
    while (*pch)
      pch++;
    *pch++ = ' ';
    *pch = chNull;
  }
  if (gs.nAstLabel & 2) {
    SwissGetObjName(SO(pch, pes->sz), iast);
    // This check only needed for old style ephemeris files.
    if (*pch == '?' && pch[1] == ' ')
      while ((*pch = pch[2]))
        pch++;
  }
  pes->pchBest = pes->sz;

  // Determine asteroid coloring.
  rDiff = gs.nAstHi <= gs.nAstLo ? 1.0 : (real)(gs.nAstHi - gs.nAstLo);
  pes->mag = ((real)(iast - gs.nAstLo) / rDiff * rStarSpan) + rStarLite;
  pes->ki = kDefault;
  if (FSzSet(us.szAstColor)) {
    pch = (char *)SzInList(pes->pchBest, us.szAstColor, NULL);
    if (!FSzSet(pch)) {
      sprintf2(S(sz), "%d", iast);
      pch = (char *)SzInList(sz, us.szAstColor, NULL);
    }
    if (FSzSet(pch)) {
      for (pchT = pch; *pchT && *pchT != chSep && *pchT != chSep2; pchT++)
        ;
      chT = *pchT; *pchT = chNull;
      pes->ki = NParseSz(pch, pmColor);
      *pchT = chT;
    }
  }

  // As in SwissComputeStar() above, and worse: the step to the next
  // asteroid rode out of the loop with the "return", so the success path
  // recomputed the same body forever. That is what made every "-XE"
  // render in tools/graphics-matrix.sh sit until its 120-second timeout.
  iast += (fBack ? -1 : 1);
  return fTrue;
  }
}


// Like SwissComputeAsteroid(), but potentially apply a sorting method to the
// order asteroids are returned.

flag SwissComputeAsteroidSort(real jd, ES *pes)
{
  static int ces = 0, iast = 0;
  int i;

  // Simple cases when not sorting or when sorted list has been created.
  if (us.nStarSort <= 0)
    return SwissComputeAsteroid(jd, pes, fFalse);
  if (pes != NULL) {
    if (iast >= ces)
      return fFalse;
    *pes = is.rgesSort[iast];
    iast++;
    return fTrue;
  }

  // Allocate list and put all asteroids within it.
  ces = gs.nAstHi - gs.nAstLo + 1;
  if (ces > is.cesSort) {
    if (is.rgesSort != NULL)
      DeallocateP(is.rgesSort);
    is.rgesSort = RgAllocate(ces, ES, "asteroid sort");
    if (is.rgesSort == NULL)
      return fFalse;
    is.cesSort = ces;
  }
  SwissComputeAsteroid(jd, pes, fFalse);
  for (i = 0; SwissComputeAsteroid(jd, &is.rgesSort[i], fFalse); i++)
    ;
  ces = i;
  iast = 0;

  SortESArray(ces, fFalse);
  return fTrue;
}
#endif


// The name of an asteroid (iobj above zero) or of a fictitious body (its
// negative). An asteroid's comes from Ephemeris Prometheia's catalogs where
// those have the body, since a body needs no .se1 file there to have one;
// otherwise, and for every fictitious body, from the Swiss Ephemeris.
//
// A wrapper around Swiss Ephemeris' planet name lookup routine.
// swe_get_planet_name() takes no size and may fill AS_MAXCH (256) bytes --
// an asteroid name read as a whole line of seasnam.txt, or a fictitious
// body's name from seorbel.txt, either user-editable -- so the answer is
// read into a Swiss-sized buffer and copied out through the caller's
// cchMax. Callers pass cchSzDef (80: the -Ye switch handler and the
// Object Selections lookups) or cchSzMax (255: the custom-object dialogs),
// so a name is truncated at the caller's own bound, never overrun.

void SwissGetObjName(char *sz, int cchMax, int iobj)
{
  char szSwiss[AS_MAXCH], *pch;

  if (FEphPromBodyName(iobj, sz, cchMax))
    return;
  // -Ye names the body it sets, and a settings file can have one before
  // anything is computed: with no path set yet no file was found.
  SwissEnsurePath();
  if (iobj < 0)
    iobj = -iobj + SE_FICT_OFFSET_1;
  else
    iobj += SE_AST_OFFSET;
  swe_get_planet_name(iobj, szSwiss);

  // Check for object not found.
  for (pch = szSwiss; *pch; pch++)
    if (FMatchSz(" not found", pch)) {
      sprintf2(S(szSwiss), "%s", szObjUnknown);
      break;
    }
  sprintf2(sz, cchMax, "%s", szSwiss);
}


// Similar to FSwissPlanet(), this instead computes a planet's phase, angular
// diameter, and magnitude. A wrapper around swe_pheno() which computes them.
// A custom object's come from Ephemeris Prometheia, where that can say, with
// rInvalid for any it cannot.

flag FSwissPlanetData(real jd, int ind, real *rPhase, real *rDiam, real *rMag)
{
  int iobj, iflag;
  double attr[20];      // API requires at least 20 elements in output array.
  char serr[AS_MAXCH];

  if (ind == oEar)
    iobj = SE_EARTH;
  else if (ind <= oPlu)
    iobj = ind-1;
  else if (ind == oChi)
    iobj = SE_CHIRON;
  else if (FBetween(ind, oCer, oVes))
    iobj = ind - oCer + SE_CERES;
  else if (ind == oPho)
    iobj = SE_PHOLUS;
  else if (FCust(ind)) {
    if (!FEphPromPhenomena(ind, JulianDayFromTime(jd), rPhase, rDiam, rMag))
      return fFalse;
    // A size the object table has for this body stands: the user's own
    // (-YS), a moon's, or that of the body the slot is built in to hold.
    iobj = ind - custLo;
    if (rObjDiam[ind] != rObjDiamDef[ind] || rgTypSwiss[iobj] == 3 ||
      (rgTypSwiss[iobj] == rgTypSwissDef[iobj] &&
      rgObjSwiss[iobj] == rgObjSwissDef[iobj]))
      if (RObjDiam(ind) > 0.0)
        *rDiam = RAtnD(RObjDiam(ind) / 2.0 / (PtLen(space[ind]) * rAUToKm)) *
          2.0;
    return fTrue;
  } else
    return fFalse;

  iflag = GetSwissFlags();
  if (ind <= oSun && us.fBarycenter)
    iflag |= SEFLG_BARYCTR;
  if (us.fTopoPos) {
    swe_set_topo(-OO, AA, us.elvDef);
    iflag |= SEFLG_TOPOCTR;
  }

  swe_pheno_ut(JulianDayFromTime(jd), iobj, iflag, attr, serr);
  *rPhase = attr[1]; *rDiam = attr[3]; *rMag = attr[4];
  return fTrue;
}


// Wrapper around Swiss Ephemeris function to convert an altitude above the
// horizon to altitude when atmospheric refraction is taken into account.

real SwissRefract(real rAlt)
{
  real dret[20], rPress;

  rPress = 1013.25 * pow(1.0 - 0.0065 * us.elvDef / 288.0, 5.255);
  //alt[i] = swe_refrac(alt[i], rPress, us.tmpDef, SE_TRUE_TO_APP);
  swe_refrac_extended(rAlt, us.elvDef, rPress, us.tmpDef,
    0.0065/*SE_LAPSE_RATE*/, SE_TRUE_TO_APP, dret);
  return dret[1];
}


// Wrapper around Swiss Ephemeris function to get date range of ephem file.

void SwissGetFileData(real *jt1, real *jt2)
{
  int denum;

  swe_get_current_file_data(3, jt1, jt2, &denum);
}


// Return the equation of time or offset between LAT and LMT for a given date.

real SwissLatLmt(real jd)
{
  char serr[AS_MAXCH];
  real rDiff = 0.0;

  swe_time_equ(jd, &rDiff, serr);
  rDiff *= 24.0;
  return rDiff;
}


// Wrappers around Swiss Ephemeris Julian Day conversion routines.

real SwissJulDay(int month, int day, int year, real hour, int gregflag)
{
  return swe_julday(year, month, day, hour, gregflag);
}

void SwissRevJul(real jd, int gregflag,
  int *jmon, int *jday, int *jyear, real *jut)
{
  swe_revjul(jd, gregflag, jyear, jmon, jday, jut);
}
#endif /* SWISS */

/* calc.cpp */
