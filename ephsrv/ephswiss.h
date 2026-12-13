// ephswiss.h: protocol version 4 questions as Swiss Ephemeris calls.
//
// EPHEMERIS_PLUGINS_PLAN.md Appendix B, in code. One object in one profile
// becomes a SwissCall: which entry point, which body, which SEFLG bits,
// which sidereal mode, and what to tell the client about what was
// computed. Both ends of Astrolog use it -- astrolog-ephd answering the
// wire, and Astrolog's own swiss/moshier/jpl source plugins answering a
// local cast -- so the two can never disagree about what a body is.
//
// This header maps; it calls nothing. It needs only swephexp.h for the
// constants, so it compiles against upstream Swiss (the vendored copy in
// Astrolog's tree) and against the thread-safe fork alike.
//
// Canonical Swiss body first (Appendix B): a NAIF or SPK-ID that names one
// of Swiss's built-in bodies maps to that body, not to the generic
// asteroid or planetary-moon route, because the two read different files
// and their numbers differ. MapObject()'s nNative argument overrides the
// mapping when a LOCAL caller must reproduce an exact historical call
// (4.1): for bodies, hypotheticals and elements it is Swiss ipl + 1; for an
// orbit point, 1 forces swe_nod_aps over the named node/apogee bodies. It
// is a host-side hint, never a wire field -- ephproto.h is the protocol and
// nothing else -- so a server answering the wire passes 0.
//
// Known limit: Swiss derives Earth rotation for topocentric positions from
// its own delta T whatever deltaTSec says; the ΔT capability names "swiss"
// so a client can tell (3.5).

#ifndef EPHSWISS_H
#define EPHSWISS_H

#include "ephproto.h"
// The vendored header, by a path relative to this file -- the one place a
// quoted include is always searched first -- so no build can reach an
// installed one. "swephexp.h" alone was found through whatever -I came
// next: the Qt makefiles' "-I ." got the vendored copy, and the console
// build, which has no -I and reaches this header through ephreq.h,
// compiled ephprom.cpp against the thread-safe fork in /usr/local/include
// on any machine that had installed it, and failed on every machine that
// had not (the first release dry run with Prometheia always compiled in).
#include "../swephexp.h"

#include <string>

namespace eph {
namespace swiss {

enum CallKind {
  kCallCalc = 0,     // swe_calc / swe_calc_ut
  kCallPctr = 1,     // swe_calc_pctr (planet-centred observer)
  kCallNodAps = 2,   // swe_nod_aps / swe_nod_aps_ut
  kCallFixstar = 3,  // swe_fixstar2 / swe_fixstar2_ut
  kCallElements = 4, // the fork's orbital-elements entry point
  kCallHouse = 5,    // swe_houses_armc_ex2, one point of one system (3.5b)
};

struct SwissCall {
  int kind = kCallCalc;
  int32_t ipl = 0;             // body (calc, pctr, nod_aps)
  int32_t iplCenter = -1;      // pctr observer body
  int32_t iflag = 0;           // SEFLG_* including the ephemeris bits
  int32_t nodMethod = 0;       // SE_NODBIT_*
  int point = 0;               // nod_aps: which of the four answers (0..3)
  bool fOpposite = false;      // named node body: add 180 deg (descending)
  bool fOrbitPoint = false;    // the REQUEST asked for kind 1, whatever this
                               // resolved to -- the Moon's points resolve to
                               // named BODIES and would otherwise look like
                               // ordinary ones to the observer check below
  bool fSidereal = false;
  int32_t sidMode = 0;         // swe_set_sid_mode triple
  double sidT0 = 0.0, sidAyanT0 = 0.0;
  bool fTopo = false;          // swe_set_topo(lon, lat, height)
  double topo[3] = {0.0, 0.0, 0.0};
  bool fUT = false;            // call the _ut entry point with UT1 instants
  bool fAddDeltaT = false;     // UT1 instants plus deltaTSec, then ET entry point
  std::string star;            // fixstar name
  int hsys = 0, hpoint = 0;    // kCallHouse: A.22 system, A.23 point
  int32_t resolvedNaif = kNaifNone;
  bool fApproximated = false;
};

// SEFLG_SWIEPH, SEFLG_MOSEPH or SEFLG_JPLEPH: the plugin's choice.
using EphFlag = int32_t;

// NAIF / SPK-ID -> Swiss body (Appendix B). Returns a per-object error code
// (A.17). *pflagExtra receives SEFLG_CENTER_BODY for body centres.
inline uint16_t BodyFromNaif(int32_t naif, int32_t *pipl, int32_t *pflagExtra,
                             int32_t *presolved, bool *pfApprox) {
  *pflagExtra = 0;
  *presolved = naif;
  *pfApprox = false;
  if (naif == 10) { *pipl = SE_SUN; return kOErrNone; }
  if (naif == 301) { *pipl = SE_MOON; return kOErrNone; }
  if (naif == 199 || naif == 1) { *pipl = SE_MERCURY; return kOErrNone; }
  if (naif == 299 || naif == 2) { *pipl = SE_VENUS; return kOErrNone; }
  if (naif == 399) { *pipl = SE_EARTH; return kOErrNone; }
  if (naif == 0 || naif == 3) return kOErrUnsupported;       // SSB, EMB
  if (naif >= 4 && naif <= 9) { *pipl = SE_MARS + (naif - 4); return kOErrNone; }
  if (naif >= 499 && naif <= 999 && naif % 100 == 99) {
    // Body centres, from the planetary-moon files (sepm*.se1).
    *pipl = SE_MARS + (naif / 100 - 4);
    *pflagExtra = SEFLG_CENTER_BODY;
    return kOErrNone;
  }
  if (naif >= 401 && naif <= 998 && naif % 100 != 0 && naif % 100 != 99) {
    *pipl = SE_PLMOON_OFFSET + naif;   // planetary moons
    return kOErrNone;
  }
  if (naif > 20000000 && naif < 2147483647) {
    int32_t n = naif - 20000000;
    if (n >= 1 && n <= 4) { *pipl = SE_CERES + (n - 1); return kOErrNone; }
    if (n == 2060) { *pipl = SE_CHIRON; return kOErrNone; }
    if (n == 5145) { *pipl = SE_PHOLUS; return kOErrNone; }
    if (n == 134340) {   // Pluto's asteroid number: Swiss answers the planet
      *pipl = SE_PLUTO;
      *presolved = 9;
      *pfApprox = true;
      return kOErrNone;
    }
    // Swiss computes ipl*100 + 9099 for a centre-of-body lookup and indexes
    // by ipl: past this bound that is undefined behaviour (ephproto.h
    // kObjIdMax, EPHEMERIS_REVIEW.md S-fork).
    if ((int64_t)SE_AST_OFFSET + n > (0x7FFFFFFF - 9099) / 100) return kOErrUnknownBody;
    *pipl = SE_AST_OFFSET + n;
    return kOErrNone;
  }
  return kOErrUnknownBody;
}

// The profile's options as SEFLG bits and sidereal/topocentric state.
inline uint16_t ApplyProfile(const Profile &pf, uint8_t timeScale, double deltaTSec,
                             SwissCall *c, std::string *why) {
  int32_t f = 0;
  if (pf.speeds) f |= SEFLG_SPEED;
  switch (pf.observer) {
    case kObsGeo: break;
    case kObsTopo:
      f |= SEFLG_TOPOCTR;
      c->fTopo = true;
      c->topo[0] = pf.siteLonEastDeg;
      c->topo[1] = pf.siteLatDeg;
      c->topo[2] = pf.siteHeightM;
      break;
    case kObsHelio: f |= SEFLG_HELCTR; break;
    case kObsBary: f |= SEFLG_BARYCTR; break;
    case kObsBody: break;   // the caller maps observerBody (pctr)
    default: *why = "observer"; return kOErrUnsupported;
  }
  if (pf.plane == kPlaneEquator) f |= SEFLG_EQUATORIAL;
  if (pf.form == kFormRectangular) f |= SEFLG_XYZ;
  switch (pf.frame) {
    case kFrameTrueOfDate: break;
    case kFrameMeanOfDate: f |= SEFLG_NONUT; break;
    case kFrameJ2000: f |= SEFLG_J2000 | SEFLG_NONUT; break;
    case kFrameIcrf: f |= SEFLG_ICRS | SEFLG_J2000 | SEFLG_NONUT; break;
    default: *why = "frame"; return kOErrUnsupported;
  }
  // The correction masks Swiss can honour (A.3 tag 0x0004).
  switch (pf.corrections) {
    case kCorrMask: break;
    case 0: f |= SEFLG_TRUEPOS; break;
    case kCorrLightTime | kCorrDeflection: f |= SEFLG_NOABERR; break;
    case kCorrLightTime | kCorrAberration: f |= SEFLG_NOGDEFL; break;
    case kCorrLightTime: f |= SEFLG_NOABERR | SEFLG_NOGDEFL; break;
    default: *why = "Swiss cannot switch light time off alone"; return kOErrUnsupported;
  }
  if (!pf.zodiac.empty()) {
    int idx = ZodiacIndex(pf.zodiac);
    if (idx < 0) { *why = "zodiac"; return kOErrUnsupported; }
    c->fSidereal = true;
    f |= SEFLG_SIDEREAL;
    if (ZodiacIsUser(pf.zodiac)) {
      c->sidMode = SE_SIDM_USER;
      c->sidT0 = pf.anchorEpoch.Sum();
      c->sidAyanT0 = pf.anchorAyanamsaDeg;
    } else {
      c->sidMode = idx;
    }
    if (pf.siderealPlane == kSidPlaneAnchor) c->sidMode |= SE_SIDBIT_ECL_T0;
    else if (pf.siderealPlane == kSidPlaneInvariable) c->sidMode |= SE_SIDBIT_SSY_PLANE;
    else if (pf.siderealPlane != kSidPlaneDate) { *why = "sidereal plane"; return kOErrUnsupported; }
  }
  switch (timeScale) {
    case kTimeTT: break;
    case kTimeUT1:
      if (IsCanonicalNaN(deltaTSec)) c->fUT = true;
      else c->fAddDeltaT = true;
      break;
    default: *why = "Swiss takes UT1 or TT, not TDB"; return kOErrUnsupported;
  }
  c->iflag = f;
  return kOErrNone;
}

// One object in its profile. eph is SEFLG_SWIEPH, SEFLG_MOSEPH or
// SEFLG_JPLEPH. Returns a per-object error code (A.17); *why says what,
// without quoting instants or places (3.8).
inline uint16_t MapObject(const Object &o, int32_t nNative, const Profile &pf,
                          uint8_t timeScale, double deltaTSec, EphFlag eph, SwissCall *c,
                          std::string *why) {
  *c = SwissCall();
  // 3.5: ARMC and true obliquity are answered for house points only.
  if (o.kind != kObjHouse && (pf.columns & (kColArmc | kColObliquity))) {
    *why = "the ARMC and obliquity columns belong to house points";
    return kOErrUnsupported;
  }
  if (o.kind == kObjHouse) {
    // 3.5: no correction applies to a house point, so the correction mask
    // does not enter; ApplyProfile is handed the one mask it always accepts.
    Profile p = pf;
    p.corrections = kCorrMask;
    uint16_t e = ApplyProfile(p, timeScale, deltaTSec, c, why);
    if (e) return e;
    if (pf.observer != kObsTopo) {
      *why = "a house point needs a topocentric profile: it supplies the site";
      return kOErrUnsupported;
    }
    if (pf.plane != kPlaneEcliptic || pf.form != kFormSpherical ||
        pf.frame != kFrameTrueOfDate || pf.siderealPlane != kSidPlaneDate) {
      *why = "a house point is an ecliptic longitude of the true equinox of date";
      return kOErrUnsupported;
    }
    if (pf.columns & (kColSigma | kColLightTime)) {
      *why = "the sigma and light time columns do not apply to a house point";
      return kOErrUnsupported;
    }
    c->kind = kCallHouse;
    c->hsys = o.system;
    c->hpoint = o.point;
    c->iflag |= eph;
    return kOErrNone;
  }
  uint16_t err = ApplyProfile(pf, timeScale, deltaTSec, c, why);
  if (err) return err;
  c->iflag |= eph;
  int32_t extra = 0;
  switch (o.kind) {
    case kObjBody: {
      if (nNative > 0) {
        c->ipl = nNative - 1;
        c->resolvedNaif = o.naif;
      } else {
        err = BodyFromNaif(o.naif, &c->ipl, &extra, &c->resolvedNaif, &c->fApproximated);
        if (err) { *why = "no Swiss body for this id"; return err; }
      }
      c->iflag |= extra;
      break;
    }
    case kObjOrbitPoint: {
      c->resolvedNaif = o.naif;
      c->fOrbitPoint = true;
      if (o.point > kOrbitPointMax || o.method > kOrbitMethodMax) {
        *why = "orbit point";
        return kOErrUnsupported;
      }
      // 3.5a: the Sun and the solar-system barycentre have no orbit about
      // their centre. (Swiss answers the Sun's as the Earth's, which is a
      // different point from the one asked for.)
      if (o.naif == 10 || o.naif == 0) {
        *why = "this body has no orbit about its centre";
        return kOErrUnsupported;
      }
      // Method 3 is pinned to the ephemeris's total solar-system GM (3.5a),
      // and what Swiss's SE_NODBIT_OSCU_BAR uses is not verified, so this
      // mapping does not offer it rather than answer a differently defined
      // point.
      if (o.method == kMethOscuBary) {
        *why = "barycentric osculating elements are not served";
        return kOErrUnsupported;
      }
      // The Moon's named node and apogee bodies (what Astrolog's built-in
      // objects have always used), unless the caller forces swe_nod_aps --
      // OR THE OBSERVER IS TOPOCENTRIC, because Swiss does not serve these
      // named points topocentrically and does not say so.
      //
      // Asked with SEFLG_TOPOCTR, the named bodies return a position
      // BYTE-IDENTICAL to the geocentric one while the rate columns change.
      // Measured at J2000, the osculating apogee from Zurich and from Quito
      // -- sites 10,000 km apart -- gives longitude 252.99417262479935 for
      // both and for the geocentre, with dlon 1.6376 geocentrically and
      // 1.6792 at BOTH sites. So the site reaches the rate and not the
      // place, and the rate it reaches is not a function of the site
      // either. The six columns describe no single observer, which 3.5a
      // forbids outright: a rate is the derivative of the coordinates
      // answered beside it.
      //
      // The error is the lunar parallax, up to about a degree, against the
      // 0.06 arcsec by which swe_nod_aps's own direction differs from the
      // named body's (registry 1.2). Trading 0.06" of direction for a
      // degree of parallax is not a close call.
      //
      // GEOCENTRIC ANSWERS ARE UNTOUCHED and still come from the named
      // bodies, whose direction is the one an independent engine agrees
      // with to 0.003 arcsec -- so the server's golden legs stayed bit-exact and
      // this costs nothing where Swiss was right.
      //
      // Found by the Ephemeris Prometheia rate sweep, which asked for
      // objects our own sweep's list did not contain: eight rows over our
      // advertised 5e-3 deg/day, worst 7.93e-2. Our own sweep's worst, the
      // topocentric osculating node at 1800, reproduced on their side to
      // six digits -- the same measurement, a wider object list.
      if (o.naif == 301 && nNative != 1 && pf.observer != kObsTopo) {
        int32_t named = -1;
        if (o.point == kPtAscNode || o.point == kPtDescNode) {
          // NOT SE_MEAN_NODE for the mean node, though it is a named body.
          // Swiss answers that question twice and the two differ in
          // DISTANCE: the named body returns the Moon's mean distance
          // constant (384,400 km) with zero latitude and distance rates,
          // swe_nod_aps the radius the mean orbit has at the node
          // (368,148.6 km at J2000). The direction agrees to 8.7e-13
          // degrees. A constant is not a distance to anything, and a
          // client re-centring the point -- which Astrolog does for any
          // non-geocentric chart -- lands 4.18 arcsec out with it. So the
          // mean node falls through to swe_nod_aps below, which is also
          // what calc.cpp's local path now does, keeping the two in step.
          if (o.method == kMethOsculating) named = SE_TRUE_NODE;
          // ONLY for a named body. SE_MEAN_NODE and SE_TRUE_NODE are the
          // ASCENDING node, so a descending one is that plus 180 degrees;
          // swe_nod_aps returns both and the caller picks, so flipping
          // there too would hand back the ascending node under the
          // descending one's name. Setting this before the named lookup
          // had succeeded did exactly that the moment the mean node
          // started falling through -- caught by the server's golden
          // gate's descending-node leg on the next run, which is what that
          // gate was for.
          if (named >= 0)
            c->fOpposite = o.point == kPtDescNode;
        } else if (o.point == kPtApo) {
          if (o.method == kMethMean) named = SE_MEAN_APOG;
          else if (o.method == kMethOsculating) named = SE_OSCU_APOG;
          else if (o.method == kMethInterpolated) named = SE_INTP_APOG;
        } else if (o.point == kPtPeri && o.method == kMethInterpolated) {
          named = SE_INTP_PERG;
        }
        if (named >= 0) {
          // The Moon's named points are geocentric definitions. The
          // engine does not refuse a heliocentric or barycentric flag
          // on them -- it fills all six columns with zeros and reports
          // success (sweph.c's lunar-node branch) -- which would reach
          // the wire as a successful row of 0s (3.9a rule 3). Refuse
          // here instead; 3.5a's orbit-point table is geo/topo only.
          if (pf.observer == kObsHelio || pf.observer == kObsBary) {
            *why = "the Moon's named points are geocentric; a heliocentric "
              "or barycentric observer is not served";
            return kOErrUnsupported;
          }
          c->kind = kCallCalc;
          c->ipl = named;
          // Nodes and apsides of the Moon are geocentric points; Swiss
          // answers them under any observer flag (zeroing the result at
          // helio/bary), which the guard above refuses for us.
          break;
        }
      }
      if (o.method == kMethInterpolated) {
        *why = "interpolated points exist only for the Moon's apsides";
        return kOErrUnsupported;
      }
      int32_t ipl, resolved;
      bool fApprox;
      err = BodyFromNaif(o.naif, &ipl, &extra, &resolved, &fApprox);
      if (err || extra) { *why = "no Swiss body for this orbit"; return err ? err : (uint16_t)kOErrUnsupported; }
      c->kind = kCallNodAps;
      c->ipl = ipl;
      c->point = o.point;
      switch (o.method) {
        case kMethMean: c->nodMethod = SE_NODBIT_MEAN; break;
        case kMethOsculating: c->nodMethod = SE_NODBIT_OSCU; break;
        case kMethOscuBary: c->nodMethod = SE_NODBIT_OSCU_BAR; break;
        case kMethFocal:
          if (o.point != kPtApo) { *why = "the focal point replaces the aphelion only"; return kOErrUnsupported; }
          c->nodMethod = SE_NODBIT_OSCU | SE_NODBIT_FOPOINT;
          break;
        default: *why = "orbit method"; return kOErrUnsupported;
      }
      break;
    }
    case kObjStar:
      c->kind = kCallFixstar;
      c->star = o.name;
      break;
    case kObjHypothetical: {
      int idx = -1;
      for (int i = 0; i < kHypotheticalTokenCount; i++)
        if (o.name == kHypotheticalTokens[i]) idx = i;
      if (nNative > 0) c->ipl = nNative - 1;
      else if (idx >= 0) c->ipl = SE_FICT_OFFSET + idx;
      else { *why = "unknown hypothetical body"; return kOErrUnknownBody; }
      break;
    }
    case kObjElements:
      c->kind = kCallElements;
      break;
    case kObjDesignation: {
      // Plain numbers are numbered asteroids; names need a lookup table the
      // caller owns (LOOKUP, 3.4).
      const std::string &s = o.name;
      bool fDigits = !s.empty() && s.size() <= 9;
      for (char ch : s) fDigits = fDigits && ch >= '0' && ch <= '9';
      if (!fDigits) { *why = "designation not found"; return kOErrUnknownBody; }
      int32_t n = std::stoi(s);
      if (n <= 0) { *why = "designation not found"; return kOErrUnknownBody; }
      err = BodyFromNaif(20000000 + n, &c->ipl, &extra, &c->resolvedNaif, &c->fApproximated);
      if (err) { *why = "designation not found"; return err; }
      break;
    }
    default:
      *why = "object kind";
      return kOErrUnsupported;
  }
  if (pf.observer == kObsBody) {
    int32_t iplC, resolvedC;
    bool fApproxC;
    err = BodyFromNaif(pf.observerBody, &iplC, &extra, &resolvedC, &fApproxC);
    // AN ORBIT POINT IS REFUSED FROM A BODY-CENTRED OBSERVER whatever it
    // resolved to. Testing c->kind alone caught the swe_nod_aps points and
    // MISSED the Moon's, because those resolve to Swiss's named node and
    // apogee BODIES and so arrive here as kCallCalc -- indistinguishable
    // from an ordinary body by that test.
    //
    // What they got instead was swe_calc_pctr() on a point that has no
    // heliocentric position of its own, and the answers were not merely
    // differently defined, they were impossible: seen from the Mars
    // barycentre at J2000, where the Earth and Moon both sit at 1.85 AU,
    // the Moon's osculating apogee and ascending node came back IDENTICAL
    // to each other at 1.384 AU, and the descending node at 0.0026 AU --
    // inside Mars's own orbit. Found by the Prometheia cross-test's points
    // leg, which asks every orbit point from the Sun, the barycentre and
    // Mars's centre and compares each against the Earth answered in the
    // same request: whatever a Moon point means, it is within 0.003 AU of
    // the Earth.
    //
    // Refusing is what the mean node and both perihelia already did, by
    // falling through to swe_nod_aps; this makes the other four agree with
    // them instead of contradicting them.
    if (err || extra || c->fOrbitPoint || c->kind != kCallCalc) {
      *why = c->fOrbitPoint ? "an orbit point has no place seen from another "
                              "body's centre"
                            : "no Swiss body for this observer";
      return err ? err : (uint16_t)kOErrUnsupported;
    }
    if (iplC == c->ipl) { *why = "the observer is the body"; return kOErrUnsupported; }
    c->kind = kCallPctr;
    c->iplCenter = iplC;
  }
  return kOErrNone;
}

// 3.4 META corrApplied: the correction terms live in the Swiss call that
// answers this object -- the capability set for this kind and this observer,
// independent of the mask the request asked for. Measured on the fork, not
// inferred (work log 0c, re-verified live before encoding); this return
// value IS the field's contents.
inline uint8_t CorrectionsLive(const SwissCall &c, uint8_t observer) {
  switch (c.kind) {
    case kCallHouse:
      return 0;   // no correction applies to a house point (3.5)
    case kCallPctr:
      // Light time and aberration, and NOT deflection.
      //
      // swe_calc_pctr() re-bases aberration on the centring body -- it
      // passes xxctr to swi_aberr_light() -- but deflection is applied by
      // swi_deflect_light(), which takes no observer at all and builds its
      // geometry from pldat[SEI_EARTH]. So the bending is computed from a
      // vector relative to JUPITER using the EARTH's Sun geometry, which
      // is not the deflection seen by any observer.
      //
      // Refereed by the Prometheia project against USNO Circular 179's
      // grav_vec, implemented from the formula rather than from either
      // engine: 63 of 64 rows fail, worst Mars in 2075 bent 0.544" where
      // the textbook gives 0.00066", and the Sun's own light bent 9-22
      // mas from Jupiter -- which nothing can do. Reading the source then
      // found the missing observer above.
      //
      // This is upstream Swiss and this project does not patch that fork,
      // so the honest answer is to stop CLAIMING the term: what a server
      // advertises it promises, and what META reports must be what ran.
      // The advertisement in eph_srv.cpp drops deflection for this
      // observer to match.
      return kCorrLightTime | kCorrAberration;
    case kCallNodAps:
      // Light time is never applied: the underlying positions are always
      // true ones (iflg0 carries SEFLG_TRUEPOS) and only aberration and
      // deflection are applied afterwards, to the point. For the Moon
      // deflection is forced off, and aberration runs for a heliocentric
      // observer only (swecl.c swe_nod_aps_r).
      if (c.ipl == SE_MOON)
        return observer == kObsHelio ? kCorrAberration : 0;
      return kCorrDeflection | kCorrAberration;
    case kCallFixstar:
      // Deflection and aberration, honoured as asked for a geocentric or
      // topocentric observer; the star path applies no light time at all
      // (sweph.c's fixstar block), and plaus_iflag() forces the pair off
      // for a heliocentric or barycentric one.
      return observer == kObsHelio || observer == kObsBary ? 0
                              : (kCorrDeflection | kCorrAberration);
    default:  // kCallCalc
      // The Moon's osculating and interpolated named points are computed by
      // lunar_osc_elem(), which consults exactly one flag, SEFLG_TRUEPOS:
      // light time is live, aberration and deflection are never consulted.
      // The mean lunar elements are analytic: no term applies to them.
      if (c.ipl == SE_TRUE_NODE || c.ipl == SE_OSCU_APOG ||
          c.ipl == SE_INTP_APOG || c.ipl == SE_INTP_PERG)
        return kCorrLightTime;
      if (c.ipl == SE_MEAN_NODE || c.ipl == SE_MEAN_APOG) return 0;
      // A body: plaus_iflag() turns aberration and deflection off inside
      // every heliocentric and barycentric call; light time stays live.
      return observer == kObsHelio || observer == kObsBary ? kCorrLightTime
                                                           : kCorrMask;
  }
}

// A.11: the Swiss sidereal mode token for SE_SIDM_* number n, or NULL.
inline const char *ZodiacTokenForSwissMode(int n) {
  if (n >= 0 && n < kZodiacTokenCount - 1) return kZodiacTokens[n];
  if (n == SE_SIDM_USER) return "user";
  return nullptr;
}

// ---- The other direction: a Swiss call as a version 4 question ---------------
//
// What a client that decides in Swiss terms -- Astrolog's FSwissPlanetSpec()
// -- puts on the wire, so a server asked the question makes the call the
// client would have made locally. Exact for every body, observer and flag
// Astrolog computes with, with two documented exceptions that follow from
// Appendix B choosing the canonical body: an asteroid numbered 1-4, 2060,
// 5145 or 134340 asked by number (SE_AST_OFFSET+N) is answered from the
// named body's file, and the Moon's ascending or descending node or apogee
// asked through swe_nod_aps is answered by the named node and apogee
// bodies. Both name the same point in the sky; neither is the same bits.
// An unnumbered body (an SPK-ID, over 20000000) goes one way only:
// BodyFromNaif() refuses it, being past Swiss's ipl bound.

// A plain Swiss body as a NAIF/SPK-ID. False for the named lunar points and
// hypotheticals (ObjectFromSwiss handles those) and for ids with no form.
inline bool NaifFromSwissBody(int32_t ipl, int32_t *pnaif) {
  if (ipl == SE_SUN) *pnaif = 10;
  else if (ipl == SE_MOON) *pnaif = 301;
  else if (ipl == SE_MERCURY) *pnaif = 199;
  else if (ipl == SE_VENUS) *pnaif = 299;
  else if (ipl >= SE_MARS && ipl <= SE_PLUTO) *pnaif = 4 + (ipl - SE_MARS);
  else if (ipl == SE_EARTH) *pnaif = 399;
  else if (ipl == SE_CHIRON) *pnaif = 20002060;
  else if (ipl == SE_PHOLUS) *pnaif = 20005145;
  else if (ipl >= SE_CERES && ipl <= SE_VESTA) *pnaif = 20000001 + (ipl - SE_CERES);
  else if (ipl == SE_AST_OFFSET + 134340 || ipl == SE_AST_OFFSET + 20134340)
    *pnaif = 9;   // Pluto by its asteroid number: the planet, as Swiss answers
  else if (ipl > SE_AST_OFFSET + 20000000)
    // Not an asteroid number but an SPK-ID already: an unnumbered body's
    // (2026 ED138 is 54667839) is its only number, and is what its .se1
    // file is named by. Adding 20000000 to it names another body, and
    // refusing it, as this did until 2026-12-12, meant no version 4
    // engine was ever asked for one.
    *pnaif = ipl - SE_AST_OFFSET;
  else if (ipl > SE_AST_OFFSET)
    *pnaif = 20000000 + (ipl - SE_AST_OFFSET);
  else if (ipl > SE_PLMOON_OFFSET + 400 && ipl < SE_PLMOON_OFFSET + 1000 && (ipl % 100) != 0)
    *pnaif = ipl - SE_PLMOON_OFFSET;
  else
    return false;
  return true;
}

// One Swiss object -- a body, or with point 0..3 (A.13) one of its
// swe_nod_aps answers by nodMethod -- as a wire object in profile 0.
inline bool ObjectFromSwiss(int32_t ipl, int point, int32_t nodMethod, Object *o) {
  *o = Object();
  if (point >= 0) {
    if (point > kOrbitPointMax || !NaifFromSwissBody(ipl, &o->naif)) return false;
    o->kind = kObjOrbitPoint;
    o->point = (uint8_t)point;
    if (o->naif == 10 || o->naif == 0) return false;   // no orbit (3.5a)
    // Mean elements exist for the planets; asked for a small body's mean
    // node or apsis, Swiss answers the osculating one, so that is the question.
    if (nodMethod == SE_NODBIT_MEAN) o->method = o->naif >= 20000000 ? kMethOsculating : kMethMean;
    else if (nodMethod == SE_NODBIT_OSCU) o->method = kMethOsculating;
    else if (nodMethod == (SE_NODBIT_OSCU | SE_NODBIT_FOPOINT) && point == kPtApo) o->method = kMethFocal;
    else return false;
    return true;
  }
  struct { int32_t ipl; uint8_t point, method; } const kNamed[] = {
    {SE_MEAN_NODE, kPtAscNode, kMethMean}, {SE_TRUE_NODE, kPtAscNode, kMethOsculating},
    {SE_MEAN_APOG, kPtApo, kMethMean}, {SE_OSCU_APOG, kPtApo, kMethOsculating},
    {SE_INTP_APOG, kPtApo, kMethInterpolated}, {SE_INTP_PERG, kPtPeri, kMethInterpolated},
  };
  for (const auto &n : kNamed)
    if (ipl == n.ipl) {
      o->kind = kObjOrbitPoint;
      o->naif = 301;
      o->point = n.point;
      o->method = n.method;
      return true;
    }
  if (ipl >= SE_FICT_OFFSET && ipl < SE_FICT_OFFSET + kHypotheticalTokenCount) {
    o->kind = kObjHypothetical;
    o->name = kHypotheticalTokens[ipl - SE_FICT_OFFSET];
    return true;
  }
  o->kind = kObjBody;
  return NaifFromSwissBody(ipl, &o->naif);
}

// SEFLG bits, a swe_calc_pctr() centre (-1 for none), a swe_set_sid_mode()
// mode (its t0 and ayan_t0 zero) and a swe_set_topo() site, as a profile.
// False for a combination version 4 has no form for.
inline bool ProfileFromSwiss(int32_t iflag, int32_t iplCenter, int32_t sidMode,
                             const double topo[3], Profile *pf) {
  const int32_t kKnown = SEFLG_JPLEPH | SEFLG_SWIEPH | SEFLG_MOSEPH | SEFLG_SPEED |
    SEFLG_SIDEREAL | SEFLG_NONUT | SEFLG_TRUEPOS | SEFLG_HELCTR | SEFLG_BARYCTR |
    SEFLG_TOPOCTR | SEFLG_NOABERR | SEFLG_NOGDEFL | SEFLG_J2000 | SEFLG_ICRS |
    SEFLG_EQUATORIAL | SEFLG_XYZ;
  *pf = Profile();
  if (iflag & ~kKnown) return false;
  bool fHelioFlag = (iflag & (SEFLG_HELCTR | SEFLG_BARYCTR)) != 0;
  if (iplCenter >= 0) {
    // swe_calc_pctr() drops the helio- and barycentric bits after they
    // have turned aberration and deflection off.
    if (iflag & SEFLG_TOPOCTR) return false;
    Object oc;
    if (!ObjectFromSwiss(iplCenter, -1, 0, &oc) || oc.kind != kObjBody) return false;
    pf->observer = kObsBody;
    pf->observerBody = oc.naif;
  } else if (iflag & SEFLG_TOPOCTR) {
    // Swiss turns the helio- and barycentric bits off under this one.
    if (!(std::fabs(topo[0]) <= 180.0 && std::fabs(topo[1]) <= 90.0 && std::isfinite(topo[2])))
      return false;
    pf->observer = kObsTopo;
    pf->siteLonEastDeg = topo[0];
    pf->siteLatDeg = topo[1];
    pf->siteHeightM = topo[2];
  } else if (iflag & SEFLG_BARYCTR) {
    pf->observer = kObsBary;
  } else if (iflag & SEFLG_HELCTR) {
    pf->observer = kObsHelio;
  }
  if (iflag & SEFLG_TRUEPOS) {
    pf->corrections = 0;
  } else {
    uint8_t m = kCorrMask;
    if (iflag & SEFLG_NOABERR) m &= (uint8_t)~kCorrAberration;
    if (iflag & SEFLG_NOGDEFL) m &= (uint8_t)~kCorrDeflection;
    // The mask is what the caller's flags SAY, not what Swiss will make of
    // them: swe_calc() and swe_calc_pctr() turn aberration and deflection
    // off for a heliocentric, barycentric or planet-centred call
    // themselves, but swe_nod_aps() honours the bits as given, so
    // narrowing the mask here would move every orbit point of a
    // heliocentric chart (measured at 5.8e-3 degrees for Jupiter's node).
    // One planet-centred case must still be narrowed: Astrolog reaches
    // swe_calc_pctr() with the heliocentric bit set, which Swiss trades for
    // exactly that pair before it computes anything.
    if (pf->observer == kObsBody && fHelioFlag) m = kCorrLightTime;
    pf->corrections = m;
  }
  pf->plane = (iflag & SEFLG_EQUATORIAL) ? kPlaneEquator : kPlaneEcliptic;
  pf->form = (iflag & SEFLG_XYZ) ? kFormRectangular : kFormSpherical;
  if (iflag & SEFLG_ICRS) {
    if (!(iflag & SEFLG_J2000)) return false;
    pf->frame = kFrameIcrf;
  } else if (iflag & SEFLG_J2000) {
    pf->frame = kFrameJ2000;
  } else if (iflag & SEFLG_NONUT) {
    pf->frame = kFrameMeanOfDate;
  }
  pf->speeds = (iflag & SEFLG_SPEED) ? 1 : 0;
  if (iflag & SEFLG_SIDEREAL) {
    const char *tok = ZodiacTokenForSwissMode(sidMode % SE_SIDBITS);
    int32_t bits = sidMode - sidMode % SE_SIDBITS;
    if (tok == nullptr || sidMode < 0 || sidMode % SE_SIDBITS == SE_SIDM_USER) return false;
    pf->zodiac = tok;
    if (bits == SE_SIDBIT_SSY_PLANE) pf->siderealPlane = kSidPlaneInvariable;
    else if (bits == SE_SIDBIT_ECL_T0) pf->siderealPlane = kSidPlaneAnchor;
    else if (bits != 0) return false;
  }
  return true;
}

// Two SEFLG sets that Swiss computes identically: what plaus_iflag() adds
// and drops, applied to both, and the ephemeris bits and the plane bit's
// dependants left alone. For the round trip checks of the above.
inline int32_t SwissEffectiveFlags(int32_t iflag, bool fPctr) {
  if (iflag & SEFLG_TOPOCTR) iflag &= ~(SEFLG_HELCTR | SEFLG_BARYCTR);
  if (iflag & SEFLG_BARYCTR) iflag &= ~SEFLG_HELCTR;
  if (iflag & (SEFLG_HELCTR | SEFLG_BARYCTR)) iflag |= SEFLG_NOABERR | SEFLG_NOGDEFL;
  if (iflag & SEFLG_J2000) iflag |= SEFLG_NONUT;
  if (iflag & SEFLG_SIDEREAL) iflag |= SEFLG_NONUT;
  if (iflag & SEFLG_TRUEPOS) iflag |= SEFLG_NOGDEFL | SEFLG_NOABERR;
  if (fPctr) iflag &= ~(SEFLG_HELCTR | SEFLG_BARYCTR);
  return iflag;
}

}  // namespace swiss
}  // namespace eph

#endif  // EPHSWISS_H
