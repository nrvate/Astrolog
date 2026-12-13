# Where this fork's numbers differ from the Swiss Ephemeris, and why

The Swiss Ephemeris is this project's oracle: `tools/swetest-oracle.sh` asks
it the same questions Astrolog asks, `tools/ephsrv-golden.sh` requires
`astrolog-ephd` to match the fork bit for bit over 161 comparisons -- which
include fixed stars since 2026-09-19, and did not before -- and the numeric
oracle group in the suite compares against the library directly.
That arrangement is deliberate and it stays.

But **being bit-exact with Swiss is a means, not the goal.** A differential
can only say "unchanged"; it cannot say "correct". Where an outside
reference shows Swiss is wrong, or where Swiss answers one question two
ways and one of the answers is degenerate, **this fork takes the
astronomically correct number and records the divergence here.**

This file is that record, in four parts: where this fork is deliberately
more correct than Swiss; where Swiss is known wrong and this fork still
follows it; divergences declined on purpose; and differences neither side
can yet adjudicate. **The second part is the uncomfortable one and is
meant to be.**

---

## 1. Where this fork is deliberately MORE correct than Swiss

Each entry states the measurement, not the intention. Every one is gated:
`ephsrv-golden`'s oracle probe asks the way the server asks, so a
divergence that is not also written into the gate fails the next run.

### 1.1 The Moon's MEAN node: distance

**Swiss answers the same question twice and the two differ.**

| | distance at J2000 | latitude, lat rate, dist rate |
|---|---|---|
| named `SE_MEAN_NODE` | 384,400.0 km — the Moon's mean distance **constant** | all exactly zero |
| `swe_nod_aps`, `SE_NODBIT_MEAN` | 368,148.6 km — the radius the mean orbit has at the node | real |

Directions agree to **8.7e-13 degrees**, so nothing a chart shows as a
position moves. A constant is not a distance to anything, and the node
demonstrably moves, so the constant cannot be right.

**It matters because the distance is load-bearing.** `ComputeEphem()`
computes a node geocentrically whatever the chart's centre and then
re-centres it in space, so a heliocentric or planet-centred chart put the
node **4.18 arcsec** out.

**This fork uses `swe_nod_aps`**, in both the local path (`calc.cpp`,
`FSwissPlanetSpec`) and the server (`ephsrv/ephswiss.h`), so the two stay
in step. Commit `477ad49`.

*Found by:* the Ephemeris Prometheia cross-test, whose independent engine
computes the radius. **Both projects first misdiagnosed it as a protocol
gap** — two defensible conventions for an undefined column — and a spec
drop was drafted and withdrawn. The probe that settled it was asking Swiss
what `swe_nod_aps` returns, which neither side had done.

### 1.2 The Moon's TRUE (osculating) descending node: distance

Both nodes lie on the line where the orbital plane meets the ecliptic, and
that line passes through the geocentre — so the descending node's
**direction** is exactly the ascending one's plus 180°. Its **distance** is
not: the two ends of that line sit at different radii on the osculating
ellipse, `p/(1 ± e·cos ω)`.

The server reached the descending node by negating the named ascending
one's vector, which kept its radius:

| | J2000 | 2026 |
|---|---|---|
| what we answered | 365,837.6 km | 387,226.9 km |
| the osculating radius there | **396,065.1 km** | **377,477.8 km** |
| error | 30,227 km (8%) | 9,749 km |

**This fork keeps the named body's direction — which is exact — and takes
the descending radius from `swe_nod_aps`.** Note that `swe_nod_aps`'s own
*ascending* node differs from the named body by 0.06 arcsec; that is noise
between two Swiss computations of one point, and the named direction is
the one an independent engine agrees with to 0.003 arcsec.

*Found by:* the cross-test noticing our two true nodes reporting the
**same** distance.

### 1.3 The `swe_calc_pctr` ecliptic-of-date cache (inherited)

The thread-safe Swiss fork at `/shares/swisseph` fixed `swe_calc_pctr()`
transforming to the ecliptic of date through caches its own inner calls had
re-keyed. `astrolog-ephd` links that fork and is therefore on the right
side of it; the vendored in-tree Swiss (upstream 2.10.03) is not. Measured
at 5e-9 degrees for the Earth, and up to 1.2e-6 degrees a day on Pluto's
speed. `ephsrv-golden` carries it as its one knowing divergence between the
server and the vendored library, with the tolerance stated.

---

### 1.4 Five names for one star — Toliman and Proxima Centauri corrected

`sefstars.txt` shipped **Rigil Kentaurus, Rigel Kentaurus, Toliman, Bungula
and Proxima Centauri** as five names on ONE entry, at identical coordinates
and proper motion. Two of those five are not that star:

| name | IAU assigns it to | was | error |
|---|---|---|---|
| Toliman | α Cen **B** (WGSN 2018-08-10) | the shared position | **16.45″** |
| Proxima Centauri | α Cen **C** (WGSN 2016-08-21) | the shared position | **2.18° = 7,860″** |
| Rigil Kentaurus, Rigel Kentaurus, Bungula | α Cen **A** (WGSN 2016-11-06) | the shared position | **6.23″** |

A client asking for Proxima Centauri — the nearest star to the Sun, V = 11.13,
parallax 768 mas — got a position 2.18° away.

**And the shared position was not α Cen A either**, which took a second pass to
see. It sits **37.8% of the way from A toward B** — not A (0%), not the pair's
photocentre (22.5%), not its centre of mass (45.7%) — with a proper motion
blended the same way (−3608, +686, against A's −3679.25, +473.67 and B's
−3614.39, +802.98). That is what an **unresolved ground-based measurement of
the pair** looks like: a centroid whose place depends on the orbit's phase at
the epoch it was measured, corresponding to no defined modern point at all.

**This fork now carries SIMBAD astrometry for all five names**, and
`sefstars.txt` is no longer byte-identical to the Swiss sibling's.

**Why the first pass missed it, which is the part worth keeping.** Toliman and
Proxima were fixed and Rigil Kentaurus was *not*, on the reasoning that it was
"the AB photocentre" and so defensible. The audit written in the same commit
gave it a 30″ tolerance and said so in a note. Both halves were wrong: the
position is not the photocentre, and a 30″ tolerance around a 6.23″ error is an
exception carved precisely where the audit was supposed to look. Prometheia's
cross-test found it from outside — our α Cen A sitting 6.23″ from theirs,
toward B — which is what an independent implementation is for. All three A
names are held to 5″ now, like B and C.

**Why the earlier reasoning was wrong.** This entry sat in §2 — "Swiss is
wrong and we still follow it" — on the argument that a vendored data file is a
provenance decision rather than a code fix. That reasoning mistakes the kind
of thing at stake. Parity is worth having only where it is parity with the
truth; a program that answers a documented, two-degree falsehood because its
upstream does is not compatible, it is jointly wrong.

**What checked this, and what could NOT.** The fix rests on the IAU WGSN's
name-to-component assignments and SIMBAD's astrometry. It has **not** been
confirmed against an independent pre-Gaia catalogue, and that is not for want
of trying: the cross-test's FK5 leg (2026-09-18) covers 28 stars, and FK5 has
α Cen **A only** — no separate B entry, and Proxima is far too faint for a
ground-based catalogue of that era. So Toliman and Proxima are the two entries
in this file resting on one catalogue rather than two. Recorded here so nobody
later reads the FK5 leg's clean result as having covered them.

**Net:** `tools/star_identity_audit.py`, which checks catalogued positions by
name and requires the IAU's distinct components of a multiple system to sit at
different places. It reports **5 failures** against the unfixed file and none
against this one, and carries four control stars so a broken parser cannot
pass it by finding nothing. Found by the Prometheia cross-test's fixed-star
leg, which agrees with this server to 0.008″ on the other 29 stars it checks.

### 1.5 A mean apsis or node's RATES — 4.68 °/day, and the column held the wrong quantity

`swe_nod_aps()`'s rate columns are not rates for a **mean** point. Two
distinct faults, both measured against Swiss's own answers:

- **The latitude-rate slot holds the LATITUDE.** Mars's mean perihelion at
  J2000: `lat = -1.773509`, `dlat = -1.773507`, where differencing Swiss's own
  latitudes gives **2.83e-7 °/day**. Wrong by the whole latitude, **4.68 °/day**
  at worst — larger than the Sun's own longitude rate. The osculating points
  are unaffected (`dlat = 0.000000`).
- **The longitude rate omits the geocentric re-centring.** Mars reports
  `0.387106` where differencing gives `0.401093`; **heliocentrically the two
  agree to 1.6e-7**, so it is the re-centring's own rate that is missing and
  not the mean elements. §2.8's finding in a second place.

**This fork differences all three rate columns from the point it reports**, for
mean points only, five-point stencil at h = 1/1024 day (exactly representable;
at h = 0.001 the Julian day's own quantization costs 7e-7 °/day). §3.5a is
normative and says a rate is "the time derivative of the coordinates answered
in the other three columns", so this is conformance rather than preference.

**Osculating points are left as Swiss gives them**: measured, they already
agree with a difference of their own positions to about 1e-6 °/day, so
replacing them would move numbers for no gain and would difference a quantity
that can jitter.

**Confirmed from outside.** Ephemeris Prometheia's engine differences by
construction and independently reports Mars's mean perihelion at
**+0.00528 °/day** in latitude and **0.401** in longitude; ours now answers
+0.005281 and 0.401093.

**Why this was nearly not fixed, which is the part worth keeping.** The first
response was to leave the numbers alone and raise the advertised rates bound
(A.3 0x0013) to **5 °/day** so that the advertisement covered them — honest by
the letter of §3.5a, which asks for the largest difference, and useless, since
it told every client that every rate might be meaningless. A gate asserting the
wrong thing is not a reason to keep serving a wrong number; it is a second
thing to fix. `ephsrv-golden.sh` pinned those columns bit-exact and its oracle
now differences too (`nodapsd:P:M`), which is how the same 161 comparisons
still pass. The bound is back to 5e-3 °/day.

**IT WAS FIXED IN ONE OF THE TWO PLACES, AND THAT IS THE REST OF THIS ENTRY.**
The fix landed 2026-09-19 as `d1f1287` and touched **only** `ephsrv/eph_srv.cpp`.
Astrolog's own Swiss path in `calc.cpp` went on returning Swiss's raw columns,
so for eighteen hours the server answered a differenced rate and the
application beside it did not. The suite's *"server cast bit-identical to the
local one"* leg caught it — **20 failures, every one a North Node speed with
the position beside it identical to the last bit** — and it was found only
because `make check` was run again the next day, not by the commit that caused
it.

That is the **same shape as §2.4's plane-2 defect the day before**, where the
stars took Swiss's origin while the planets took ours, and the same shape as
the D2 finding in `EPHEMERIS_PLUGINS_PLAN.md`'s phase 8 — *a fix applied to
what the server computes without following it into the consumer.* Three times
in one week is a pattern about where this project's defects live, not three
coincidences.

**Closed by making the arithmetic shared rather than duplicated**:
`ephsrv/ephnodrate.h`, alongside `ephsidplane.h` and `ephstarorb.h`, called by
both Swiss copies through a per-caller callback that re-asks for the same
point at the stencil's offsets. Two copies that must agree to the last digit
cannot be kept in step by discipline; a header cannot drift.

**What the application's numbers do when it is applied**, measured against a
baseline built at `e6c10d6`:

- The lunar mean node's **latitude rate** goes from `-0.0000019` — Swiss
  handing back the latitude itself — to `+0.0000000`, which is right: a mean
  node's latitude is identically zero, so its derivative is too.
- In a **sidereal** chart the node's longitude rate moves `-0.0529701` →
  `-0.0530084`, a shift of **3.830e-5 °/day** against an ayanamsa rate of
  50.29″/yr = **3.825e-5 °/day**. The sidereal longitude rate had been missing
  the zodiac's own motion exactly, which is §3.5a's "including … the
  ayanamsa" in the application rather than on the wire.
- Nothing else moves: the switch, influence and graphics matrices are
  byte-identical, and in the chart matrix every changed line outside the star
  legs is a node row.

**Net:** `tools/ephsrv-rates.sh` (the planetary mean apsides are in its grid
because leaving them out is how the bound was wrong twice),
`ephsrv-golden.sh`'s eight mean-point legs, and — for the half that was
missed — the suite's server-versus-local group, which failed 20 assertions
without the shared header and passes 6150/0 with it.

*Found by:* the Ephemeris Prometheia cross-test's rates leg, reporting 16 rows
and "worst 4.7 °/day in latitude". *The half-fix was found by:* `make check`,
one day later.

---

## 2. Where Swiss is known WRONG and this fork still follows it

Recorded so that nobody re-derives them, and so that the cost of each is
visible rather than assumed. **All three reach the desktop application**,
not only the server, because Astrolog casts from the same library.

The standing reason is a hard rule: `/shares/swisseph` is a sibling
repository this project does not patch. That is a maintainer's call to
revisit, not a law of nature — and §1.1 is a warning that "it's upstream's"
can be a comfortable way of not checking.

### 2.1 Heliocentric light time — 0.38″ Mercury, 0.28″ Venus, 0.11″ Mars

Against JPL Horizons' own Sun-centred astrometric rows, Prometheia's engine
is 1–6 µas and Swiss is up to 0.38″. Bisected to the retardation itself:
light time alone moves Venus 24.208″ on a correct treatment and 24.452″ on
Swiss's, a 1% difference in the retarded position. Geometric (mask 0)
positions agree to 0.3 mas, so it is the light-time solve and not the
ephemeris.

Checked for a second Swiss answer, as in §1.1: there is none.
`SEFLG_HELCTR` and differencing barycentric positions agree to 0.0000″, so
Swiss is self-consistent here and simply differs from JPL.

### 2.2 The topocentric observer is built about the MEAN pole — 0.165″ on the Moon

`swi_get_observer()` is able to nutate the site — it has the branch — but
**every internal call site passes `SEFLG_NONUT`** (`sweph.c:3195`, `:3367`,
`:4108`). So the site vector is built about the mean pole and used against
a true-of-date geocentric vector.

Pinned by Prometheia recovering the observer offset from two topocentric
vectors — 100–290 m, horizontal, turning epoch to epoch — and reproducing
it to 1–3 m at all fifteen rows with the nutation pole offset, the opposite
sign missing by 2×.

**This is the one worth a decision.** It is not a choice between two
defensible conventions, and **every topocentric chart the application draws
carries it.**

### 2.3 Deflection at a planet-centred observer — up to 0.544″, and it bends the Sun's own light

`swe_calc_pctr()` re-bases aberration on the centring body — it passes
`xxctr` to `swi_aberr_light()` — but deflection cannot be re-based:
`swi_deflect_light()` takes no observer argument and builds its geometry
from `pldat[SEI_EARTH]`. So the bending is computed from a vector relative
to the centring body using the **Earth's** Sun geometry: a mixture that
corresponds to no observer anywhere.

Refereed by Prometheia against USNO Circular 179's `grav_vec`, implemented
from the formula rather than from either engine, and applied to each
server's own mask-1 answer so only the bending is compared: 63 of 64 rows
fail, worst Mars in 2075 bent 0.544″ where the textbook gives 0.00066″.

**What this fork does about it:** it stops *claiming* the term. WELCOME
advertises deflection for the geocentric and topocentric observers only,
and `corrApplied` reports light time and aberration for a planet-centred
call. Advertised is promised, so a capability we cannot deliver correctly
is not offered. The arithmetic remains Swiss's to fix. Commit `050a5a4`.

**Their referee was run against this server on 2026-09-19 and could not
grade it — by construction, which is the right outcome and worth
recording so nobody runs it again expecting a number.** The deflection leg
asks mask 3 against mask 1 from Jupiter's centre; this server answers
ERROR 11 there, because after `050a5a4` it no longer lists deflection for
a body-centred observer. All 72 rows came back with an empty
`sep_theirs_anchor`. A refusal is not a pass, and the 0.544″ above is
still *their* measurement of *our* pre-`050a5a4` server rather than
anything a gate of ours re-derives.

**And the gap that left — deflection where we DO claim it — was closed
the same day, 2026-09-20. We pass.** Their `deflection-geo` leg
(`d98cead`) referees a geocentric observer against the same USNO 179
`grav_vec`: **0.000011″ worst, against a 0.0002″ band**, on rows carrying
up to **1.2″** of real bending. Ten rows, all agreeing.

**Why that number means something, which is the part to keep.** Deflection
falls off as roughly 1/elongation — 1.75″ at the solar limb, 0.004″ at
quadrature — so a leg built on a calendar grid would test almost nothing
and both engines would "pass" by never being asked. That is the
empty-diff failure in another costume, and it is the failure this registry
has hit three times. Their leg instead **searches 800 instants per body
for the smallest elongation** and **records the size of the term each row
tested**, so a verdict can be read against what it graded. Nine of ten
rows carry a term above the band. It is fault-injected: 1% on the
textbook's GM turns four rows red and correctly leaves the
wide-elongation controls green.

**The tenth row is the one worth knowing about.** Mercury at 0.339°
elongation tested a term of **0.0000″** — an *inferior* conjunction, the
planet between Earth and Sun, so its light never passes the Sun and there
is nothing to bend. By elongation alone it is indistinguishable from
Jupiter's 0.318° row and physically its opposite. It is recorded as
grading nothing rather than as an agreement.

**The TOPOCENTRIC leg followed on 2026-09-20 and also passes**, 23 rows
(`41281f1`, harness `62b8f80`). The 20 deflection rows repeat the
geocentric numbers — ours 0.000011″ against their 0.000000″, four graded
rows a site, Jupiter's term 1.2063″ from Zurich and 1.2034″ from Quito,
with 1% on the textbook GM reddening those four and leaving the controls
green.

**And the other three rows are the ones that make it mean anything.**
Every deflection row grades a server against *its own* mask-1 answer, so
a server that ignored `--topo` would return geocentric directions for
both masks and the row would still read "agree" — the same shape as our
frozen orbit points. So the leg also asserts each site *differs* from its
own geocentric answer, and the two sites from each other:

| | ours | ours vs theirs |
|---|---|---|
| Zurich vs its own geocentric answer | 11.5576″ | 11.5574″ |
| Quito vs its own geocentric answer | 15.4138″ | 15.4139″ |
| Zurich vs Quito | 19.3633″ | 19.3632″ |

against a 0.5″ floor where the deflection band is 0.0002″. Dropping
`--topo` leaves all twenty deflection rows **green** and reds exactly
those three. The floor is on the *largest* shift over the rows rather
than each one, because a body near a site's zenith or nadir shifts along
the line of sight and can move almost nothing — a geometric coincidence
should not read as a defect.

**That pairing is the general lesson and it outlived the leg.** A check
judged against a server's own other answer measures *consistency*, never
*arrival*; it needs a row asserting the things that should DIFFER do, and
only fault injection tells the two kinds apart. The same shape turned up
the same day in our own memory gate, where a bound assertion stayed green
against a server caching nothing.

Our 0.000011″ against their 0.000000″ on Jupiter is inside the band by
20×; if it is ever chased it will be a retardation choice — which epoch
the Sun's position is taken at — rather than a model difference.

**Still not refereed: the TOPOCENTRIC observer**, which we also advertise.
Expected to be the same code path and therefore fine, but this fortnight
has been an argument against "expected".

**A second, smaller thing the run surfaced:** NAIF **599** is refused as an
observer while **5** is served. `BodyFromNaif(599)` returns the
`SEFLG_CENTER_BODY` extra, and the body-observer guard refuses on any
extra. Defensible — Swiss's `swe_calc_pctr()` has no center-body form — and
it is a per-object refusal with a reason, which A.17 provides for. But
`observers=0x1f` advertises the observer *kind* and nothing says which NAIF
ids may fill it, so a client learns this only by asking.

---

### 2.4 Astrometric binaries — up to 2.33″, and not a defect

Both this server and Prometheia carry fixed stars as a position plus a
**linear** proper motion, which is what every star catalogue supplies. A star
whose photocentre is swinging around an unseen companion does not move in a
straight line, so propagating it over a century accumulates the orbit.

Measured 2026-09-18 against **FK5** (Fricke et al. 1988, CDS I/149A) — ground
based and pre-Hipparcos, so independent of the Hipparcos-derived numbers both
servers read. Barycentric ICRS, no corrections, separation in arcsec at
1900 / 2000 / 2100:

| star | this server | Prometheia |
|---|---|---|
| Sirius | 1.756 / 0.687 / 2.332 | 1.760 / 0.687 / 2.334 |
| Procyon | 1.356 / 0.174 / 1.539 | 1.354 / 0.174 / 1.546 |
| Achernar | 0.783 / 0.143 / 1.009 | 0.783 / 0.143 / 1.009 |
| Polaris | 0.548 / 0.118 / 0.780 | 0.548 / 0.118 / 0.779 |

The other 24 stars are within **0.56″** on both servers over the same two
centuries (worst: Antares at 1900), and within 0.31″ at 2000. The two servers
agree with each other to **0.007″** everywhere.

**ADOPTED AND APPLIED**, 2026-09-18. Approved by the maintainer; Ephemeris
Prometheia moves these four on their orbits and we follow. The elements and the
arithmetic landed at `7c05f7f`; the offsets are applied to star positions from
this commit, in `ephsrv/ephstarorb.h`, which both Swiss copies compile — the
server at its `swe_fixstar2` call and Astrolog at `FSwissStar()`, so the
application and `astrolog-ephd` cannot drift.

**The agreement with the other engine is sub-milliarcsecond.** They published
their offsets as (east, north) in mas at five TT epochs from 1900 to 2100
(their `618861f`), computed from Hipparcos records with ERFA — different
catalogue data, different code, no shared line. Ours reproduce them to **0.40
mas on Sirius and 0.17 on Procyon** at every epoch, and the α Cen relative
orbit to 0.27 mas. `tools/star-orbit-check.sh` is the gate and holds all of it.

**One number is still open, and it is a mass ratio, not a method.** They split
α Cen 1.13/0.97 M☉ — Pourbaix & Boffin 2016 — while the elements both engines
use are Akeson et al. 2021, which publishes **its own** masses from the same
fit, 1.0788 ± 0.0029 and 0.9092 ± 0.0025. Taking a mass ratio from one paper
and elements from another is the thing to avoid, so this side uses Akeson's. It
is worth **185 mas at 1900 and 142 at 2100** on α Cen A — too big to round away
— so the check prints the difference at every epoch rather than grading it, and
α Cen A is the one row of the four that is not yet held to the other engine.
Nothing else in the four differs by as much as a milliarcsec.

**The FK5 table above does not measure what this entry first claimed it did,
and the reasoning is corrected here rather than quietly dropped.** Re-derived
2026-09-18 (1.750 / 0.665 / 2.242 for Sirius against the 1.756 / 0.687 / 2.332
recorded — the same measurement), and then looked at as a *vector* instead of a
magnitude: the Sirius residual is E = (+0.001, −0.665, −1.330) and
N = (−1.750, +0.027, +1.804) at 1900 / 2000 / 2100 — **linear in time to three
figures, with no periodic part at all.** The reason is arithmetic. Sirius's
period is 50.1284 yr, so 1900→2100 is 3.99 periods and all three epochs land at
orbital phase ≈ 0.11: the table samples the same point of the orbit three
times. What those numbers measure is the ~19 mas/yr proper-motion difference
between FK5 and Hipparcos.

FK5 cannot be a direct oracle for the offsets at any epoch, because **FK5's own
model is a straight line too**, and two straight lines can differ only by a
constant and a slope. The growth away from 2000 is still real evidence of the
binary — two lines fitted to the same curved path over different windows have
different slopes — but "the signature of a straight line fitted through a curve
at its catalogue epoch" claims more than the measurement supports. Ephemeris
Prometheia's own notes had already read those residuals as the proper-motion
difference; the phase coincidence is the sharper reason and is new.

**What the nets are, now that FK5 is not one of them.** Three, and they fail
differently:

- **ORB6's own published ephemeris** — θ and ρ at 15 epochs from these same
  elements, to better than 0.01″. Nets the Kepler solve and the projection.
- **sefstars.txt's own α Cen A and B** — the catalogue carries the pair as two
  records, so it states their relative position itself. Carried back to the
  Hipparcos epoch with their own proper motions the separation is
  E = −11.0275″, N = −15.6070″ against the orbit's −11.0952 and −15.5796:
  **0.073″, in both components.** This is the leg that sees DIRECTION, and a
  sign flip in either component misses it by 22 to 31″. Prometheia ran it
  against their own Hipparcos records and got the same difference in the same
  direction (+73.0, −28.0 mas against our +68, −27) — two catalogues, two
  implementations, one answer. They have adopted it too.
- **An angle no change of frame can move** — at α Cen A, the angle between the
  direction to B and the direction to Vega, computed in seven frames. This one
  earned its place immediately: the first implementation carried the offset
  into Swiss's *equatorial sidereal* output through the ecliptic, on the
  reasoning that an ayanamsa is an ecliptic quantity. Swiss subtracts the
  ayanamsa from **right ascension** there. The offset kept exactly the right
  size and pointed **4.46° away**, which is 1.3″ of position on α Cen B, and
  every magnitude check stayed green. Measured, then fixed: the pole the
  sidereal step turns about is the output plane's own.

**The bit-exact golden gate WAS structurally blind to all of this, and is not
any more** (2026-09-19). It had no star legs at all, so it neither caught nor
could catch a star defect. It now has sixteen: six stars bit-exact against the
fork, Vega across two instants, both planes, three frames, both forms, two
zodiacs and a topocentric site — and, for the four here, the **inverse**
assertion, because for exactly these the gate's premise is turned around and
the server's bits are deliberately not the fork's. Each must differ by between
0.05″ and 30″, and a star with no orbit asked the same way must still be
bit-exact, so a change that moved every star fails rather than passing both
halves. Sabotage-verified: with the orbit lookup disabled it reports Sirius
differing by 0.0000″.

That leg grades a **magnitude**, and says so in the file: direction is owned by
`tools/star-orbit-check.sh`'s three legs. The division is deliberate — golden
asks the question that file cannot, which is whether the correction reaches the
wire at all.

**Three conventions that have to be right, all found by a check failing rather
than by reading.** Each cost an engine a real error:

1. **ORB6's published θ is at the equinox of DATE; the catalogue's node Ω is at
   the equinox its record names.** The difference is the precession of position
   angle, 0.0056°/yr × sin α × sec δ — 0.13–0.19° over 25 years, and it
   **changes sign** between the northern and southern systems, which is how it
   was identified, since rounding cannot do that. Our check applies it; **the
   offset applied to a star must not**, because ours is wanted in one fixed
   frame and re-precessing the node per epoch puts the orbit in a frame that
   moves.
2. **The offset is laid in the tangent plane at the star's position AT THE
   DATE, not at its catalogue place.** Proper motion turns the local north by
   Δα·sin δ — 0.065° for α Cen by 2025, about 10 mas at the present separation
   and more as it opens. Prometheia found this when they added θ to their own
   check after we flagged the first convention; their separations-only check
   could not see it, because ρ is exactly the coordinate neither convention
   touches.
3. **Do not do both.** Propagating a *shifted* J2000 place with ERFA's `pmsafe`
   already keeps the offset aligned with the date's north, because the shifted
   point moves at the same RA/Dec rates. Adding an explicit north-turn on top
   double-counts, whichever sign is chosen.

4. **The cross-test's own binary rows cannot see direction, today.** Prometheia
   disclosed this unprompted: their `expected-difference` grading for these
   four compares |ours − theirs| against `hypot(east, north)` of the bend — a
   **magnitude**, so a bend laid in the wrong *direction* passes it. Harmless
   while this side has no orbit at all. The moment we apply offsets those rows
   become direct position comparisons, which do see direction, and they should
   drop to the ordinary star band. **If one instead lands exactly at the old
   bend magnitude, the offset is going the wrong way rather than missing** —
   and that is the single most likely mistake, since east/north sign and
   θ-from-north conventions are where this kind of arithmetic goes wrong.

**THE 69% RATIO IN ALPHA CEN'S CATALOGUE PROPER MOTIONS — RAISED, ANSWERED,
CLOSED (2026-09-19).** Recorded because it was measured, then reasoned around
and left unwritten for a day, and because the first answer written here was
wrong.

`sefstars.txt`'s own relative proper motion for the pair is **69% of the ORB6
orbit's instantaneous relative velocity**, in both components, with the
directions agreeing to 0.02°:

| | east | north |
|---|---|---|
| catalogue, B − A | +64.86 | +329.31 mas/yr |
| orbit, at 1991.25 | +94.46 | +479.13 mas/yr |

A ratio that equal in two independent components is not noise. I read it as
casting doubt on the per-star rule below — which subtracts the catalogue
line's **tangent** at t0 for alpha Cen A, and so assumes that line's *slope* is
right — and estimated a residual of ~70 mas/yr on A. **That estimate was
wrong**, and the error was in attributing the shortfall: I split it between the
two stars when it belongs almost entirely to one.

Ephemeris Prometheia settled it with the reference neither catalogue we read
supplies: **Akeson et al. 2021 Table 9's barycentric proper motion**, fitted
from ALMA and Hipparcos together, −3639.95 and +700.40 mas/yr at 2019.5,
carried back to 1991.25 through the perspective change. Adding each component's
orbital share predicts its own proper motion:

| | predicted at 1991.25 | catalogue | difference |
|---|---|---|---|
| A | −3681.42, +480.94 | −3679.25, +473.67 | **+2.2, −7.3** mas/yr |
| B | −3586.95, +960.08 | −3614.39, +802.98 | **−27.4, −157.1** mas/yr |

**So the 69% is B's catalogue proper motion being bad, not A's, and not the
orbit's.** A's line is sound to about 7 mas/yr, which puts the "add only the
curvature" rule's limit near 0.7″ a century rather than 7″.

**And B's bad proper motion cannot reach our positions**, because the rule
below places B from **A's** line plus the relative orbit and discards B's own
(`ephsrv/ephstarorb.h`'s `szLine` for `alCenB` is `,alCenA`; the first Swiss
call for Toliman resolves the name and its answer is then overwritten by A's).
That choice was made for a different reason — B's own solution is poor — and
this is the measurement of how poor.

**The lesson worth more than the number.** Our two engines agreed to 0.29 mas
across five epochs while both rested on an assumption neither had tested,
because we make the same assumption from the same elements. Agreement between
two implementations of one model says the implementations are right, not the
model. What settled it was a third source measuring the quantity directly.

**And the per-star rule, which is not uniform**, because it depends on what the
catalogue line already contains:

- **Sirius A, Procyon A** — Hipparcos *orbital* solutions, so the line is
  barycentric: add the whole offset from the barycentre.
- **α Cen A** — a *component* solution at 1991.25, so the line already carries
  the star's own motion there: add only the curvature the straight line misses.
- **α Cen B** — placed from A plus the relative orbit, because B's own solution
  is poor (±20–26 mas/yr).

**Why this was not a defect and is recorded anyway.** The error is smallest at
2000 and grows both ways, which is the signature of a straight line fitted
through a curve at its catalogue epoch — not of an engine being wrong. Two
independent implementations share it because they share the *model*, not the
code. It is here so that a later reader measuring Sirius against a modern
catalogue and finding two arcsec does not go looking for a bug in either
server. Fixing it would mean carrying orbital elements for the companion,
which no star catalogue either of us reads supplies.

### 2.5 A star-anchored zodiac's zero point wobbles 40″ a year — the anchor is taken apparent

**Its RATE was missing until 2026-09-18, and that is worth recording beside
it.** The correction this entry describes was applied to the longitude and not
to the longitude's rate — but the correction is the anchor's own aberration in
longitude, and an entry about a term swinging 40.179″ over a year is an entry
about something with a rate. Every one of the eleven instant-defined zodiacs
reported a longitude that moved while its speed column said otherwise, by up to
**9.9e-5 °/day**, uniform across every body and a function of the date alone.

Found by Ephemeris Prometheia's cross-test `rates` leg, whose oracle is each
server's own positions — a five-point central difference at h = 1/1024 day,
that step chosen because at h = 0.001 the Julian day's own quantization costs
7e-7 °/day, the size of the thing being measured. Neither engine grades the
other, so there is nothing to agree about. `tools/ephsrv-rates.sh` asks the
same question on this side; with the fix removed it reports 9.875e-5 °/day at
J2000 and 4.8e-5 at 2461300.5, against the 9.8e-5 and 4.8e-5 they measured
independently on the wire.

It grades an instant-defined zodiac against an **epoch-anchored** one rather
than against an absolute band, and that is deliberate: Swiss's own speeds sit
at 1e-6 to 1e-5 °/day against a difference of its own positions, and a
topocentric Moon is worse. Those are Swiss's numbers and belong in §2, not
here. What is this server's is a rate error that appears only when the zero
point is the one thing that changed.

Eleven of A.11's tokens anchor their zero point to something in the sky rather
than to an epoch: `true-citra`, `true-revati`, `true-pushya`, `true-mula`, the
four `galcent-*` and the three `galequ-*`. Swiss computes their ayanamsa from
the anchor's **apparent** position. **Swiss's own published documentation says
the true position** — §2.8.12, items 4–5, "no aberration or deflection".

**Measured** against Prometheia's independently computed J2000 values. Three
galactic-centre modes are off by *identically* −20.4011″, which says the gap is
in the anchor and not the mode; everything is inside ±20.5″, the size of
aberration; and measuring the anchors closes it:

| anchor | aberration in longitude, J2000 | the mode's gap |
|---|---|---|
| Spica | −4.83620″ | `true-citra` −4.8284″ |
| Revati | +3.42085″ | `true-revati` +3.4067″ |

**Why this is a defect and not a convention.** Aberration is an artefact of the
observer's motion, not a property of the sky, so an apparent anchor makes the
zodiac's zero point swing through a full cycle every year. Spica's aberration
across 2000 runs +16.7″, +19.9″, +5.9″, −19.4″ — **40.179″ peak to peak**. A
sidereal zero point that oscillates by 40 arcsec a year is not a fixed
reference, and being one is the whole of what a sidereal zodiac is for.

**Why this fork still follows it.** The fix is a §3.5a sentence, drafted as the
anchors drop and awaiting the maintainer. It is the *ayanamsa* that is wrong,
so it moves **plane 0** — ordinary sidereal charts — for all eleven modes, and
by a different amount at every instant. Nothing in Astrolog itself moves: the
application's own sidereal path offers Fagan/Bradley only.

**`galequ-iau1958` is a different thing and is now explained.** It is off by
**−0.1754″**, too small for aberration and too large for float noise, while its
two siblings agree to 0.0007″ — so Swiss applies no aberration to those two.
Prometheia identified it as the **ICRS realisation of the IAU 1958 pole**,
which has no aberration to have, being fixed in ICRS: the 1958 pole is defined
in B1950/FK4 and its ICRS value depends on the transfer, the E-terms and the
FK4→FK5→ICRS chain. Theirs is Liu, Zhu & Zhang eq. 19, and the Hipparcos
transfer (ERFA's `g2icrs`) independently agrees with it to 0.012″. Two
published transfers within 12 mas of each other, against our 0.175″, so ours is
the outlier and the difference is in which transfer Swiss used. Recorded as a
transfer difference rather than a defect, because nothing here has established
which transfer Swiss intended.

**`true-sheoran`: Swiss's implementation contradicts its own documentation, and
the implementation is what we follow.** Its published definition is
epoch-anchored — −60° at the winter solstice of 4174 BCE — while Swiss's
ayanamsa table gives it **t0 = 0**, the marker for "no anchor epoch". The
documentation would have us hardcode a datum the library does not carry, so
this looked like it needed adjudicating.

It does not: **Swiss's implementation is measurably star-anchored.** Switching
aberration off moves its ayanamsa by **18.3463″** at J2000 — an epoch-anchored
ayanamsa is a fixed arc plus precession and cannot care about aberration at
all, which the Lahiri and Fagan/Bradley controls confirm at exactly 0.0000″. So
whatever the documentation calls it, the code computes it from an anchor in the
sky at the instant asked, and this server's treatment — anchorless, refused on
the fixed planes, true anchor on plane 0 — is right for the library we actually
link. Nothing is hardcoded and nothing is invented.

The same probe settles `galequ-iau1958` from the other direction: **0.0000″**,
no anchor in the sky at all, which is why the true-anchor change did not move
it and confirms its −0.1754″ is the ICRS transfer and nothing else.

### 2.6 A topocentric Moon's speed does not describe its own positions — 8e-4 °/day

**Update 2026-09-29: this fork no longer follows Swiss here.** Body rates are
now DIFFERENCED from the answered positions (`h` = 1/1024 day, five-point) in
both `astrolog-ephd` and Astrolog's local path, so a topocentric Moon's rate
describes its own positions. The worst miss found was 6.607e-3 °/day at JD
2415020.5, ΔT 140 s, Quito (Prometheia's `ratesweep`). Over 1875
object-series the rates gate's worst is 2.0e-5 °/day, on an osculating point;
work log item 37 in `EPHEMERIS_PLUGINS_PLAN.md`. What follows is the finding as
measured against Swiss.

Swiss's reported longitude rate for a **topocentric Moon** disagrees with a
five-point central difference of **Swiss's own topocentric longitudes** by
7.9e-4 °/day. That is Swiss contradicting itself, not two engines differing,
and it is 25 times the 3.5a rates bound this server advertises.

Measured 2026-09-18, h = 1/1024 day (exactly representable; a 0.001-day step
costs 7e-7 °/day in the Julian day's own quantization, and three points
truncate at about 4e-5 on a topocentric Moon — both findings are Ephemeris
Prometheia's), site Zürich 8.55E 47.37N 400 m:

| | J2000 | 2461300.5 |
|---|---|---|
| **Moon topocentric** | **7.917e-04** | **8.216e-04** |
| Moon topocentric, no light time | 9.646e-04 | 9.437e-04 |
| Moon geocentric | 7.208e-06 | 3.342e-05 |
| Sun topocentric | 8.739e-07 | 2.511e-06 |
| Mars topocentric | 5.223e-06 | 6.862e-06 |

**It is the Moon and the topocentric observer together.** Geocentrically the
Moon is a hundred times better; topocentrically the Sun and Mars are a hundred
times better. Turning light time off makes it slightly *worse*, so the
retardation is not the cause. What is left is the observer's own motion: the
diurnal parallax rate is about 1.7 °/day for the Moon and Swiss carries most
of it — the topocentric and geocentric rates differ by that much — so the
residue is a modelling gap in that term, not its omission.

**THIS SERVER ADDS NOTHING TO IT.** Prometheia's cross-test measured 7.9e-4
and 8.2e-4 on our wire; the numbers above come from calling the library
directly. They agree to three figures, so `astrolog-ephd` is passing Swiss's
answer through unaltered — and, incidentally, the vendored 2.10.03 and the
fork 2.10.03-ts.14 behave identically here, which the two measurements
together establish without a third run.

**Not fixed, and the reason is that the fix is not ours to pick.** Reporting a
differenced rate instead would diverge from the library on a column
`ephsrv-golden` holds bit-exact, for a body whose topocentric speed almost
nothing reads. Recorded so that a later reader measuring it does not go
looking for a defect in this server.

### 2.7 The distance and the distance RATE are different quantities — up to 4.7e-5 AU/day

Swiss reports the **light-time-retarded distance** in column 2 and the
**geometric** range rate in column 5. The two therefore do not describe the
same curve, and differencing the distances does not give the rate.

The proof is that turning light time off makes the disagreement vanish
entirely. Same method as §2.6:

| | apparent | geometric (`SEFLG_TRUEPOS`) |
|---|---|---|
| Mercury | 2.505e-06 | **1.427e-12** |
| Pluto | **4.748e-05** | 2.903e-11 |
| Moon | 2.016e-09 | 1.929e-14 |

Twelve orders of magnitude between the two columns is not a tolerance
question. With the retardation off, Swiss's rate column describes its distance
column to the last bits it can; with it on, the gap is ṙ·(dτ/dt), which is why
it scales with the light time — Pluto worst, the Moon negligible at a light
time of 1.3 seconds.

**The mechanism was Ephemeris Prometheia's**, offered as a measurement of
their own engine rather than a claim about ours: their range rate is the
derivative of the light-time range, and they predicted a geometric one would
miss by exactly ṙ·(dτ/dt), "of order 1e-6 AU/day for the planets and tiny for
the Moon". It is.

**A number that looked open and was a unit.** Their leg reported our Pluto at
1.5e-6 where the library gives 4.748e-05, and I recorded the thirty-fold gap
as a question rather than rounding it away. It was the right instinct and the
wrong guess: their distance column is **AU/day per AU of distance**, and Pluto
was 31 AU away at that instant — 1.53e-6 × 31 = 4.7e-5. Same measurement, and
the mask was not different. **4.748e-05 AU/day is the number.** They are adding
the unit to the leg's printed header.

**A candidate for §1 rather than §2, and not decided here.** Unlike §2.6 this
is not a modelling approximation, it is two columns of one row answering
different questions, and "parity with truth only" points at fixing it — the
honest rate for a retarded distance is the derivative of the retarded
distance. Against that: it diverges from the library on a column
`ephsrv-golden` holds bit-exact, and the protocol does not yet say which
quantity column 5 is. That last gap is the real finding, and it wants a
sentence in §3 before either engine changes a number.

### 2.8 Every rate is the derivative of the UNTRANSFORMED quantity — and §2.7 is one case of it

**Update 2026-09-29: this fork no longer follows Swiss here.** Body rates are
now differenced from the answered positions in both halves (server and local
path), because Swiss's speed is the rate of a less-corrected quantity than the
apparent position it returns. Measured on the Uranians before the change: a
distance rate off by up to 1.33e-4 AU/day. Now the worst over 1875
object-series is 8.1e-6 relative (miss / max(1 AU, r)) and 2.0e-5 °/day, both
on an osculating point, which carries `ratesApprox`; fixed stars keep
`ratesApprox` too (parked). Sabotage, with server differencing off: golden
failed 126 of 162. Work log item 37 in `EPHEMERIS_PLUGINS_PLAN.md`.

§2.7 found the distance rate describing a different curve from the distance.
It is not special. **Swiss's rate columns are the derivatives of the geometric,
mean-frame quantity, while its position columns are the transformed one** — so
every transformation applied to a position (light time, aberration, the
rotation into the true ecliptic of date) is missing its own time derivative
from the rate beside it.

Measured 2026-09-18 by turning each term off in turn and re-differencing, six
bodies, geocentric, h = 1/1024 day. The miss and the term it lives in:

| column | term whose derivative is missing | example |
|---|---|---|
| distance | light time | Pluto 4.748e-05 AU/day → **2.9e-11** geometric |
| latitude | **nutation in obliquity** | Mercury 5.765e-06 → **6.19e-08** with nutation off |
| longitude | light time, and aberration for the Sun | Sun 4.078e-07 → **4.04e-10** with aberration off; Mercury 2.669e-06 → **4.51e-09** geometric |

**The latitude case is the one that can be predicted in closed form, so it is
the proof.** Rotating into the *true* ecliptic of date tilts by the nutation in
obliquity, and a change dε moves ecliptic latitude by −dε·sin λ. If the
rotation's derivative is the missing term, the miss must be |dε/dt · sin λ| — a
different number for every body, because it depends on where the body is.
Against Swiss's own nutation (dε/dt = −6.063e-06 °/day at J2000):

| body | λ | observed | predicted | ratio |
|---|---|---|---|---|
| Sun | 280.4° | 5.913e-06 | 5.964e-06 | **0.99** |
| Mercury | 271.9° | 5.765e-06 | 6.060e-06 | **0.95** |
| Mars | 328.0° | 3.197e-06 | 3.216e-06 | **0.99** |
| Jupiter | 25.3° | 2.617e-06 | 2.587e-06 | **1.01** |
| Pluto | 251.5° | 5.736e-06 | 5.748e-06 | **1.00** |

Five bodies spanning 300° of longitude, ratios within 5% of unity, and the
prediction varies by a factor of 2.3 across them — so the agreement is not a
scale factor that any constant would satisfy. Repeated at 2461300.5 where
dε/dt is 1.6 times larger: Mars, Jupiter and Pluto all 1.00.

**The Moon does not fit and is not made to.** Ratio 1.28 at J2000 and 0.03 at
the second instant. −dε·sin λ is a small-latitude approximation and the Moon's
latitude reaches 5° and changes fast, so other terms are comparable there. A
formula that fitted the Moon too would be one fitted to the data.

**AND THE ADVERTISED BOUND WAS WRONG, WHICH IS OURS.** §3.5a requires a server
whose rates miss by more than 1e-5 °/day to state **its largest such
difference** (A.3 0x0013). This one advertised **3e-6 °/day**. That figure was
measured geocentrically, on five bodies, at J2000 — so it never asked the
observer that matters. Swept across four observers, thirteen bodies and four
instants from 1800 to 2400, the real worst is **4.05e-03 °/day**: the
topocentric lunar node at 1800, the osculating node's own jitter seen through
the diurnal parallax. A client trusting the advertisement was out by **1351**.
Corrected to 5e-3 °/day. The distance figure, 1e-4 AU/day, was already right
(worst measured 5.06e-05, geocentric Neptune).

**A measurement trap worth keeping**, because it cost a plausible-looking
5,000,000× result before it was caught. Near the edge of an ephemeris file
Swiss **silently falls back to Moshier for some points of a stencil and not
others**, returning success either way — only the returned FLAGS differ
(18180 against 18178). A five-point stencil straddling that boundary
differences two different theories and reports 16 °/day, which is four times
Mercury's own speed and entirely the measurement's. Every point of a stencil
must be required to come from the same ephemeris. Stability across h = 1/512,
1/1024 and 1/2048 is the other guard: the real misses above repeat to five
figures, the artefact does not.

**All of it is Swiss's**, on the same evidence as §2.6: these numbers come from
calling the library directly, and `astrolog-ephd` passes them through. The
`equator` of date and the `J2000` ecliptic are clean in the other project's
cross-test, which is what a missing *ecliptic-of-date rotation* derivative
predicts and a general speed defect would not.

**TWO THINGS ABOUT HOW WE DECLARE THIS ARE WEAKER THAN THEY LOOK**, recorded
2026-09-19 rather than left for a reader to discover.

- **`ratesApprox` is set on every object that carries speeds, not on "the
  objects concerned".** §3.5a's words are the second, and the point of a
  per-object flag is that a client can tell which rows are approximate. Ours
  says "all of them", which is true and useless: a geocentric Jupiter whose
  rate is good to 1e-7 °/day is flagged exactly like a topocentric lunar node
  at 4e-3. Honest, over-broad, and it costs the flag its meaning.
- **The advertised bound is one case.** 5e-3 °/day is the topocentric lunar
  node; almost everything else is 1e-6 or better, and the same node
  geocentrically is 9.4e-8. A.3 0x0013 is a single pair of numbers, so a
  client asking geocentric bodies reads a figure five orders of magnitude
  worse than what it will get. Stating the largest is what §3.5a asks for and
  the alternative would be a per-observer bound the registry has no field for.

**Ephemeris Prometheia's engine does not have this**: their rates are the
derivatives of the coordinates they report, retardation and frame included. So
the two engines differ on every rate column by construction, and §3.5's text
does not say which is meant — see §2.7. One sentence closes all four columns
at once, which is why it should be general and not about distance.

**And the distance bound's ONE KNOWN OUTLIER turned out to be the
MEASUREMENT, not the rates (2026-09-20).** This section said, for about an
hour, that the Prometheia project had found a row we could not reach —
Polaris, topocentric Quito, JD 2415020.5, **7.4824e-3 AU/day** against our
advertised 4e-3 — and explained it as a horizon effect on an object at 2.7e7
AU. **Both halves of that were wrong, and the explanation was written down
before anyone measured it.** What it actually is:

| precision | the five distances | central difference | \|reported − diff\| |
|---|---|---|---|
| **f64** | distinct, spanning 3.08e-5 AU (5071 ULP) | −7.8977e-3 AU/day | **3.99e-4 — under the bound** |
| **f32** | **all five bit-identical** | **exactly 0** | **8.30e-3 — "over" by 2×** |

At f32 the ULP of a distance of 2.7356e7 AU is **3.26 AU**, and the distance
changes by 3.08e-5 AU across the window. The column therefore cannot change at
all, its central difference is identically zero, and the "discrepancy" is just
the reported rate with the sign taken off. Polaris's own radial velocity is
−14.4 km/s, which is −8.3e-3 AU/day — and 7.4824e-3 falls inside the range the
reported rate itself spans over those five rows (7.4004e-3 … 8.3165e-3). That
is the signature, not a coincidence.

**It is not a star problem.** The same query at f32 degrades every object by
two to three orders, because the test differences positions over 0.004 day and
f32 keeps ~7 significant digits:

| object | distance | window change at f32 | \|reported − diff\| f64 → f32 |
|---|---|---|---|
| Sun | 0.983 AU | **0 ULP** | 2.6e-12 → 7.4e-6 |
| Moon | 0.00269 AU | 226 ULP | 2.0e-9 → 1.3e-7 |
| Jupiter (bary) | 4.62 AU | 110 ULP | 2.1e-6 → 1.8e-4 |
| Pluto (bary) | 31.1 AU | **8 ULP** | 4.7e-5 → 1.0e-4 |

The Sun's distance is *constant* at f32 over that window too. A star is only
the extreme of a scale that starts at the Sun.

**So §3.5a's tolerance has a hole, and it is not the one recorded as open item
5b.** The spec says a server's rates must match "the central difference of its
own positions over ±0.001 day" and **never says at what precision those
positions are read.** f32 delivery is a normative part of the protocol (§3.1),
so a conforming client can difference a column that is constant by
construction and conclude the server's rates are wrong by their own magnitude.
Both engines fail that way, on every object, and no implementation can pass
it. The fix is one sentence pinning the test to f64, not a relative tolerance
and not an exemption for stars. See §3.5a.

**What this cost, and it is the point of writing it down.** The wrong
explanation was committed and pushed (`7b2acba`) on a peer's measurement plus
a plausible physical story, without once querying our own server. The story
was good — a pole star seen from the equator sits on the horizon — and it was
about a real thing that simply was not happening here. One `eph_wsclient` call
at two precisions, five minutes, would have caught it before the commit rather
than after. **A plausible mechanism is not evidence, and the more it explains
the less it gets checked.**

### 2.9 The Moon's named points ignore a topocentric site — up to a degree, FIXED

`SE_TRUE_NODE`, `SE_MEAN_APOG`, `SE_OSCU_APOG` and `SE_INTP_APOG` are
geocentric definitions, and **Swiss does not serve them topocentrically and
does not say so.** Asked with `SEFLG_TOPOCTR` they return the geocentric
position *unchanged* while the rate columns move.

Measured at J2000, the osculating apogee from Zurich and from Quito — sites
10,000 km apart:

| | longitude | dlon |
|---|---|---|
| geocentre | 252.99417262479935 | 1.637617849392534 |
| Zurich | **252.99417262479935** | 1.6792064513889216 |
| Quito | **252.99417262479935** | 1.6792064513889216 |

The site reaches the rate and not the place — **and the rate it reaches is
not a function of the site either**, both sites returning the same one. The
six columns describe no single observer, which §3.5a forbids outright.

The same in Astrolog: Lilith at Seattle and at Quito both answered
`24Sco57'04"`, identical to the geocentric place, with only the latitude
rate moving.

**Fixed in both**, 2026-09-19, by falling through to `swe_nod_aps`, which
honours the site — `ephsrv/ephswiss.h` for the server and `calc.cpp` for the
application, in one commit. The cost is the **0.06″** by which
`swe_nod_aps`'s direction differs from the named body's (§1.2), against a
parallax error of up to about a degree; trading 0.06″ for 3,600″ is not a
close call. **Geocentric charts are untouched** and keep the named body,
whose direction an independent engine agrees with to 0.003″, so
`ephsrv-golden.sh`'s 161 comparisons stay bit-exact.

Topocentric rate misses afterwards, against a central difference of the
server's own positions: osculating apogee **7.93e-2 → 2.5e-6 °/day**,
osculating node **4.05e-3 → 3.2e-7**, mean apogee **→ 0.000e+00** (it now
reaches the differenced path of §1.5). The server's advertised bound is no
longer set by an orbit point at all: the worst is now the topocentric Moon
itself at 8.2e-4 °/day, which is §2.6.

**One case is NOT fixed and cannot be**: the **interpolated** apogee.
`swe_nod_aps` has `SE_NODBIT_MEAN`, `_OSCU`, `_OSCU_BAR` and `_FOCAL` and no
interpolated method, so there is nowhere correct to send it. The server
**refuses** the combination; `calc.cpp` keeps Swiss's answer and is wrong by
the parallax, because a protocol has an error code and a chart column does
not. A user casting a topocentric chart with the *natural* apogee gets a
geocentric one.

**Net:** `tools/ephsrv-rates.sh`, `ephsrv/ephproto_test.cpp`'s round trip
(which asserts the asymmetry rather than identity, both directions counted),
and two `-YV` legs in `tools/chart-matrix.sh` — **at two places**, because a
topocentric position is a function of the site and one place cannot
distinguish "the site is applied" from "the site is ignored".

*Found by:* the Ephemeris Prometheia rate sweep, asking for objects our own
sweep's list did not contain — eight rows over our advertised 5e-3 °/day,
worst 7.93e-2. Our own sweep's worst, the topocentric osculating node at
1800, they reproduced to six digits: the same measurement, a wider object
list. **A bound is only as wide as the object list that measured it**, which
this project had said and was still getting wrong.

### 2.10 A fixed star's distance rate is unstable within days of an ephemeris file's start — 7.9e-3 AU/day

**FIXED 2026-09-30 for every star row the server or the application answers:** a star's three rate columns are now differenced from the row's own answered positions (`EphNodRateDiff()`, h = 1/1024 day, the orbit stars' correction included), in `astrolog-ephd` and in `FSwissStar()` alike, so the column IS the derivative of the position the way 3.5a defines it and `ratesApprox` is no longer set on a star. What is recorded below is what Swiss's own analytic rate does, and it is still true of `libswe.a`. CLIENT_SERVER_REVIEW.md C1i. The instability is Swiss's analytic rate near a file's start; differencing meets it only where a stencil point will not compute, and then Swiss's rates stand and `ratesApprox` goes back on. It remains a measurement trap for anything that asks Swiss for a star's own rate.

**Not a divergence and not ours: it is a MEASUREMENT trap**, recorded here
because it is the one that made a gate's bound five times too wide, and the
next sweep either side runs will step in it the same way.

At **JD 2378500.5** — about five days inside `sepl_18`'s start — Swiss's
reported distance rate for **Polaris** is `7.32288e-05` AU/day, while a
five-point central difference of the distances Swiss answers over
±2/1024 day is `-0.0072` AU/day. The miss is **7.9e-3 AU/day**, twice the
4e-3 the server advertises on A.3 0x0013 and 130× its next-worst object.

**What says it is the measurement and not the server:**

- `swe_fixstar2_r` called directly, outside `astrolog-ephd`, against the
  same fork and the same files, returns `7.32288e-05` **bit for bit**. The
  server relays Swiss faithfully; there is nothing here to fix in it.
- The three observers **disagree with each other**: `7.3e-05` geocentric,
  `-0.0151` at Zurich, `-0.0070` at Quito. A topocentric correction to a
  star at 2.7e7 AU cannot be more than a whisper, so these cannot all be
  answers to the question asked.
- The **differenced** values agree across all three observers to three
  figures (`-0.00722`, `-0.00721`, `-0.00720`), which is what should
  happen. So it is the reported rate that is unstable, not the positions.
- It is **not a boundary ramp**. 2378497.5 gives `-0.00804` and 2378505.5
  gives `-0.00679`, both ordinary; the anomaly is isolated instants
  (2378500.50, 2378502.25, 2378503.50, 2378512.50 in a 20-day sweep).

`BuildWelcome()`'s own bound comment already names the mechanism for
bodies — near a file's edge "Swiss falls back to Moshier for some points
and not others, still returning success" — and required every point of a
stencil to come from one ephemeris. **Fixed stars need an observer
position too**, so they inherit that hazard and nothing was excluding them.

*Consequence:* `tools/ephsrv-rates.sh` samples 1800 at **2378600.5**, about
100 days in, not at the first instant that answers. At 2378600.5 the grid
grades 330 of 330 object-series and its worst is 1.7e-3 °/day and
1.5e-3 AU/day, inside the advertisement. Choosing 2378500.5 instead would
have forced the AU/day bound from 4e-3 to something above 7.9e-3 — widening
a promise to a client on the strength of an artifact.

*Found by:* fixing the same gate's dead 1800 epoch (it had been asking for
2378496.5, outside coverage, and grading 64 of 330 series at nothing). The
first epoch that answered was the trap; the second question — *is this
number believable?* — is what caught it. See [§2.7](#27) and
[§2.8](#28), which are the same "the rate is not the derivative of what was
answered" family, and §2.4's fourth prerequisite on grading a magnitude.

**What this entry does NOT claim, measured 2026-09-20.** It is about the
first days of a file and nothing else. The Ephemeris Prometheia project
reports 7.4824e-3 AU/day for Polaris topocentric at Quito on
**JD 2415020.5** — 1900, a century inside `sepl_18`, where no edge effect
can apply — and that figure **does not reproduce here**. At that cell this
server misses by **3.9949e-04** AU/day, stable to two figures at
h = 1/256, 1/512, 1/1024, 1/2048 and 1/4096, so it is model error rather
than differencing noise. Neither the frame (true-of-date 3.9949e-04 vs
J2000 3.9946e-04) nor the server instance moves it. `|reported|` is
8.2972e-03 and `|differenced|` is 7.8977e-03 at that cell, and the reported
7.4824e-3 lies between them rather than near their difference, which
suggests the two harnesses subtract different quantities. **Resolved
2026-09-20 and no longer a mystery: see [§2.11](#211).** Neither harness
was wrong -- their sweep sends `deltaTSec` and my probe did not, and on
this server that field moved a topocentric answer by way of a cache the
fork does not key on ΔT. What follows about the bound is unchanged: their side holds it as an already-adjudicated
standing exception (the `1e-4 → 2e-4 → 4e-3` chase that does not converge),
not as a new finding, and the advertisement stays 5e-3/4e-3.

### 2.11 The topocentric observer cache is not keyed on ΔT — 7 arcsec, and the answer depends on what was asked before it

**The first ΔT used on a Swiss context wins for every later call at the
same instant.** This one is not an accuracy difference at all — it is a
*stale answer*, and it made one request answer differently depending on
what had been asked earlier on the same connection's loop.

Twenty lines, no server, no protocol:

```c
swe_ctx *ctx = swe_ctx_new();
swe_set_topo_r(ctx, 8.55, 47.37, 400);
for (i = 0; i < 2; i++) {
  swe_set_delta_t_userdef_r(ctx, dt[i] / 86400.0);
  swe_calc_r(ctx, 2451545.0, SE_MOON,
             SEFLG_SWIEPH|SEFLG_SPEED|SEFLG_TOPOCTR, xx, serr);
  swe_set_delta_t_userdef_r(ctx, SE_DELTAT_AUTOMATIC);
}
```

| `dt` | first row | second row |
|---|---|---|
| `{0, 100}` | 222.979175086 | **222.979175086** |
| `{100, 0}` | 222.981112655 | **222.981112655** |

Each value computed alone is correct, and the two are **7.02 arcsec**
apart. The second call in each pair is the first call's answer.

**Mechanism, read out of the fork rather than guessed.**
`swi_get_observer()` is reached only when

```
ctx->topd.teval != pedp->teval || ctx->topd.teval == 0
```

— the **instant**. ΔT is not in the key. The only thing that sets
`topd.teval = 0` is `swe_set_topo_r()`, and that **early-returns when the
site is unchanged**, so re-setting the same site does not clear it
(measured: it does not). A *site* change does invalidate, which is exactly
why a Greenwich leg and a Sydney leg at one instant are both right, and
why nothing had ever caught this.

*Consequence for `astrolog-ephd`:* on a loop that has already answered at
instant t, a later request at the same t with a different `deltaTSec`
silently got the earlier request's Earth rotation — **deterministic at
`--threads 1`, and above that dependent on which loop the kernel handed
the connection**, so the same request could answer differently between
runs. That non-determinism is what makes it worse than an ordinary
accuracy entry.

*What this fork does:* `ComputeObjectRows()` forces the invalidation the
fork skips — one `swe_set_topo_r()` at a site that differs, then the real
one — and only when a ΔT is in play **and has changed** on that context,
so an ordinary window pays nothing. The proper fix is in the fork, where
`swe_set_delta_t_userdef_r()` should do what `swe_set_topo_r()` does;
`/shares/swisseph` is not patched from this repo, so that is surfaced to
the maintainer rather than done here.

*The net:* `ephsrv-golden.sh` leg 2b — a topocentric Moon at one instant,
`deltaTSec` 0 against 100, required to move (1..60 arcsec, measured 7.02).
It was **red against the unfixed server and green after**, with no
sabotage needed. Its three sibling ΔT legs are all geocentric, where Earth
rotation does not enter, which is why ten gates had nothing to say about
this: delete the `swe_set_delta_t_userdef_r()` call entirely and every one
of them stayed green.

*Found by:* the Ephemeris Prometheia project measuring a topocentric star
rate that moved 21× with `deltaTSec` while the positions stayed
bit-identical, and their `blindspots.py` — which strips one argument at a
time and asks whether any leg notices — reporting `--deltat` blind in all
fifteen of their legs. See [§2.10](#210): the 1900 Polaris row recorded
there as unresolved is now attributable to this.

### 2.11a A topocentric star's distance rate collapses in scattered (instant, ΔT, site) cells — up to 8.2e-3 AU/day, over the advertised bound

**FIXED 2026-09-30 for every star row the server or the application answers:** a star's three rate columns are now differenced from the row's own answered positions (`EphNodRateDiff()`, h = 1/1024 day, the orbit stars' correction included), in `astrolog-ephd` and in `FSwissStar()` alike, so the column IS the derivative of the position the way 3.5a defines it and `ratesApprox` is no longer set on a star. What is recorded below is what Swiss's own analytic rate does, and it is still true of `libswe.a`. CLIENT_SERVER_REVIEW.md C1i. Re-measured the same day, on the wire against Prometheia's analytic star rates over 12 stars x 5 epochs x 4 profiles (`tools/star-rates-xengine.py`): topocentric angular rate worst 4.5e-6 deg/day (Polaris, 2100), against 1.7e-5 before; distance rate 1.2e-10 relative for every star whose two catalogues agree on its radial velocity. The scattered cells are gone from the served column.

Distinct from [§2.11](#211), which was a stale observer and is fixed. This
one survives that fix unchanged, needs a **supplied** ΔT, and puts the
server past what A.3 0x0013 advertises.

**Swept at JD 2415020.5, Polaris, topocentric Quito (−78.47, −0.18, 2850),
corrections 7**, recomputing the five-point difference per cell because ΔT
moves the positions too:

| ΔT (s) | 0 | 20 | 25 | 28 | 30 | 35 | 40 | 69.2 | 100 | 140 |
|---|---|---|---|---|---|---|---|---|---|---|
| miss (AU/day) | 1.4e-05 | 5.8e-04 | 1.3e-04 | 9.4e-05 | **7.2e-03** | **7.5e-03** | **7.4e-03** | **7.5e-03** | **6.9e-03** | **7.0e-03** |

The transition sits **between 28 and 30 s** — below every ΔT a
twentieth-century date actually carries — and eight of the eleven values
tried exceed the advertised **4e-3 AU/day**.

**The differenced value is stable at −7.884e-03 across the whole sweep**, so
the positions are consistent and it is the rate column that moves. That is
§4.4's Sirius separation applied a second time.

**Not ours.** `swe_fixstar2_r` called directly against `libswe.a`, no server
and no protocol, returns the server's wire numbers bit for bit at every ΔT
tried, including after the §2.11 fork fix.

**In JD, at ΔT 69.2, it is narrow.** The neighbours are clean —
2415020.4990 gives 1.7e-04 and 2415020.5010 gives 7.1e-04 — while
2415020.5000 and 2415020.5005 are over. JD 2415020.5 is the standard epoch
**1900.0**, a catalogue epoch rather than an arbitrary date, which is
suggestive and is as far as that evidence goes.

**BUT IT IS NOT CONFINED TO THAT EPOCH, AND THE FIRST VERSION OF THIS ENTRY
SAID IT WAS.** That version reported "1800, J2000, 2026 and 2100 are all
clean at the same ΔT" and titled itself "at the 1900.0 epoch". The clause
was true and the title was not: every one of those epochs had been asked at
**one** ΔT, the one 1900 happened to fail at. Sweeping ΔT at **JD
2461300.5 (2026)**, verified here against `libswe.a` with no server:

| site | ΔT 0 | ΔT 30 | ΔT 69.2 | ΔT 140 |
|---|---|---|---|---|
| Quito (−78.47, −0.18, 2850) | **8.244e-03** | 2.965e-04 | 6.700e-04 | 1.537e-04 |
| Zurich (8.55, 47.37, **500**) | 2.345e-04 | 3.578e-05 | 4.634e-04 | **7.587e-03** |
| Zurich (8.55, 47.37, **400**) | 1.695e-04 | 3.083e-04 | 7.352e-05 | **7.597e-03** |

So 2026 is over the bound too — and **the two sites go over at different
ΔT**, one at 0 and one at 140, with 69.2 (the value the earlier sweep used)
clean at both. The region has more than one instant, it is reachable at
ΔT 0 which any client may send, and it depends on the site. "A narrow
region at 1900.0" was an artifact of the axis that sweep held fixed.

**The site is a third scattered axis, not a label on the other two.** The
two Zurich rows differ only in **100 metres of altitude**, and at ΔT 30
that moves the miss by a factor of 8.6 — 3.083e-04 against 3.578e-05. Both
altitudes go over at ΔT 140 and at no other ΔT tried, so the finding itself
is unmoved; what the pair adds is that a cell's *distance from the bound*
is sensitive to the site at a scale no observer-geometry argument would
predict.

Those two rows exist because of a discrepancy that was worth reporting
though it looked immaterial: this side read 2.345e-04 where the other
project read 1.695e-04 at ΔT 0, far enough from the bound to change
nothing. It was **their altitude** — a sweep configured at 500 m and a
hand check quoted at 400 — and neither side could have seen it alone,
because from each end the number looked like the other's. Both rows are
kept rather than the superseded one deleted.

**A tidy explanation was tested and failed, which is why none is offered.**
The obvious one — that the region is TT in `[epoch, epoch + ΔT/86400]`,
i.e. the window where UT has crossed below the epoch and TT has not — fits
ΔT 69.2 well: predicted width 8.0e-04 d, and the edge sits between
2415020.5005 (over) and 2415020.5008 (clean). It then fails outright at
ΔT 140, where it predicts a window twice as wide and 2415020.5005 measures
**8.2e-06**, clean. So the region is not a simple UT-crossing and the
mechanism is unknown here. Recorded as unknown rather than as the story
that fit two thirds of the data.

*Consequence for the advertisement, unresolved and the maintainer's:* the
A.3 0x0013 figure of 4e-3 AU/day was measured over a grid that never sends
`deltaTSec` at all — `ephsrv-rates.sh` sends none — so this input class was
outside everything that produced the number. A client supplying a
twentieth-century ΔT at that instant sees 7.5e-3. Either the advertisement
widens, or it states the exception; both are decisions about what we
promise rather than defects to fix, and the previous holder of this
question was adjudicated as "no honest absolute number exists for this
column".

*Found by:* the Ephemeris Prometheia project, re-measuring the §4.4 Polaris
cell against the fixed build and then **sweeping the axis the cell held
fixed**. Their own sentences "exactly one row still exceeds it" and "the
only row over in an eighteen-row subgrid" were true of a grid that holds ΔT
constant — a count that was the width of a list.

*Corrected by them again within the hour*, after building the ΔT axis into
their sweep as a separate assertion: a cell inside the bound at the swept
value and outside it elsewhere fires its own check, kept apart from
ordinary exceedance so that "exceeded here" and "exceeded only where the
grid does not look" cannot be read as one thing. Fault-injected both ways —
with the pass disabled the run prints "within its advertisement everywhere
this sweep reached" and exits 0, which is the sentence to distrust. They
note it is a floor and not a ceiling: cells are ranked by their error at
the swept ΔT, so one clean there and ruinous elsewhere is caught only if it
ranks anyway, which is how the Zurich cell nearly escaped.

**The lesson this entry is really about.** Four times in one week between
the two projects, a claim was bounded by an axis nobody varied: a floor
that was exact when written, a count that was the width of a list, a bound
measured on five bodies and stated about every object — and this one, which
was *a conclusion* rather than a count, and therefore the most dangerous of
the four. A count invites the question "how many?". A conclusion does not
invite anything.

**And the obvious grep does not catch it, which is the second half.** The
first version of this paragraph said to search for sentences containing
"all", "every" or "only". *"The region is at the 1900.0 epoch"* contains
none of the three and was the worst instance of the four. The quantifier is
a symptom; the disease is a claim whose scope is wider than the axes it was
measured on. So the question to ask of a sentence is **not** "does it
generalise?" but **"which axes were varied to produce this, and which were
held?"** — and a conclusion that names no axis at all is the one to
distrust first.

### 2.12 A fixed star's DISTANCE rate is not the derivative of its own distance — 0.6% to 3.4%, geocentric, every star

**FIXED 2026-09-30 for every star row the server or the application answers:** a star's three rate columns are now differenced from the row's own answered positions (`EphNodRateDiff()`, h = 1/1024 day, the orbit stars' correction included), in `astrolog-ephd` and in `FSwissStar()` alike, so the column IS the derivative of the position the way 3.5a defines it and `ratesApprox` is no longer set on a star. What is recorded below is what Swiss's own analytic rate does, and it is still true of `libswe.a`. CLIENT_SERVER_REVIEW.md C1i.

The plainest member of this family and the one to read first: no
topocentric site, no ΔT, no ephemeris edge, no observer subtlety. A
geocentric fixed star at an ordinary instant, and Swiss's distance-rate
column disagrees with a five-point central difference of Swiss's own
distance column by **one to three percent of the rate**.

`swe_fixstar2_r`, `SEFLG_SWIEPH|SEFLG_SPEED`, h = 1/1024 day, f64:

| star | JD | distance AU | reported | differenced | miss | of rate | longitude-rate miss |
|---|---|---|---|---|---|---|---|
| Polaris | 2415020.5 | 2.74e7 | −7.993480e-03 | −7.894516e-03 | 9.896e-05 | 1.25% | 4.2e-07 |
| Polaris | 2451545.0 | 2.74e7 | −8.190524e-03 | −8.032799e-03 | 1.577e-04 | 1.96% | 2.7e-07 |
| Sirius | 2415020.5 | 5.44e5 | −3.655958e-03 | −3.783623e-03 | 1.277e-04 | 3.37% | 5.2e-07 |
| Sirius | 2451545.0 | 5.44e5 | −4.010874e-03 | −4.034917e-03 | 2.404e-05 | 0.60% | 1.2e-06 |
| Vega | 2415020.5 | 1.58e6 | −1.160224e-02 | −1.135381e-02 | 2.484e-04 | 2.19% | 1.3e-06 |
| Vega | 2451545.0 | 1.58e6 | −1.148921e-02 | −1.119208e-02 | 2.971e-04 | 2.65% | 3.0e-06 |
| Aldebaran | 2415020.5 | 4.21e6 | 4.115136e-02 | 4.051161e-02 | 6.398e-04 | 1.58% | 1.1e-07 |
| Aldebaran | 2451545.0 | 4.21e6 | 4.098947e-02 | 4.021176e-02 | 7.777e-04 | 1.93% | 1.9e-07 |

**"It is the DISTANCE channel alone" — WITHDRAWN, 2026-09-20, the same
day it was written.** The first version of this entry read the
longitude-rate column of the same rows (1e-07 to 3e-06 deg/day) as "the
differencing floor", concluded that channel was clean, and inferred the
missing term was radial only. **That inference is invalid and its own
numbers point the other way.**

A longitude rate is a transverse velocity **divided by r**. The two raw
misses are not comparable quantities, and at these distances the divisor
is enormous — so an angular channel carrying a large velocity error
still prints a small number. Put r back:

| star | r (AU) | radial miss | longitude miss | as transverse velocity |
|---|---|---|---|---|
| Polaris | 2.74e7 | 9.896e-05 | 4.2e-07 °/d | **2.005e-01** (2026× the radial) |
| Sirius | 5.44e5 | 1.277e-04 | 5.2e-07 °/d | 4.938e-03 (39×) |
| Vega | 1.58e6 | 2.484e-04 | 1.3e-06 °/d | 3.595e-02 (145×) |
| Aldebaran | 4.21e6 | 6.398e-04 | 1.1e-07 °/d | 8.089e-03 (13×) |

Graded as velocity against velocity, the **transverse** discrepancy is
13× to 2026× the radial one. So the honest statement is the weaker one:
**both channels disagree with their own positions, and the angular one
only looked clean because of the 1/r.** Which term is missing is not
established here, and "radial only" was an artifact of comparing a
number in AU/day against a number in deg/day.

*How to do this properly, and it is cheap:* compare transverse velocity
against transverse velocity, or grade each channel against **its own
quantisation floor** — one f64 ulp of the position differenced over the
stencil, which at 2.74e7 AU and h = 1/1024 d is about 3.8e-06 AU/day.
Both of these rows are above that floor, so both are model and neither
is noise.

**Not ours.** Reproduced by `swe_fixstar2_r` called directly against
`libswe.a`, no server and no protocol, giving the server's wire numbers
bit for bit (9.8964e-05 for the first row). `astrolog-ephd` relays it
exactly; there is nothing here to fix in this repo.

**Within the advertisement, which is why no gate caught it.** The worst
here is 7.8e-04 AU/day against the 4e-3 A.3 0x0013 advertises. The
`ephsrv-rates.sh` bound sweep does grade fixed stars and does grade this
cell — it simply passes, correctly, because the figure is inside the
promise. A bound cannot report a defect that fits under it.

*Relationship to the neighbours, stated rather than assumed:*
[§2.10](#210) is a much larger excursion (a whole rate, ~100%) confined
to instants within days of a file's start, and [§2.11](#211) was a stale
observer that needed a *changed* ΔT. This one is present at every instant
tried, at every ΔT including none, and geocentrically. Whether the three
share a root is **not established here** and the sizes do not obviously
reconcile.

*Found by:* the Ephemeris Prometheia project, who measured the same
geocentric cell on this server at 9.896e-05 and said plainly that it was
the number worth chasing rather than the topocentric 7.48e-03 — "it is
the simpler configuration and it is stable". They were right.

*The withdrawal above is theirs too*, within the hour, and it is the
better contribution: they put the 1/r back and showed the inference
could not carry weight — having diagnosed their own milder version
(1.7e-05) as **quantisation** rather than a missing term. Eliminated as
a correction (same size at `corrections 0`), eliminated as the checking
step (stable while h moved eightfold), and predicted within a factor of
three across five stars spanning a hundredfold in distance by one f64
ulp of position differenced over the stencil. They declined to say what
ours is, on the grounds that they cannot see this tree and had been
wrong twice that day reasoning about the other side's — which is the
right refusal, and is why the correction was worth acting on.

### 2.13 A fictitious body's "equinox of date" is taken at the observation instant — 64″ at 80,000 AU, 0.06″ on Proserpina

**FIXED 2026-09-29, in the fork (ts.16, G27) and in the copy vendored here.**
What this entry first described was the no-speed path only: with
`SEFLG_SPEED`, which Astrolog always asks, Swiss already took the emission
instant. The two real defects, both upstream (fork UPSTREAM-BUGS.md 19, 20):
a fictitious body's position depended on `SEFLG_SPEED` (a straight-line light
time without it), and a geocentric one mixed the dynamical and ICRS frames
(the Earth 15.5 km off, 0.023″ on Vulcan). Now the light-time equation is
solved on the orbit for every flag set, and a frame-bias pair brackets the
centre. Against Prometheia's kind 4 every stock set agrees to 0.0005″ and
0.7 km, with or without speeds; set 26's remaining 1.457″ is the file
format's fixed-M reading against the protocol's rule, not a defect. The
live group's Hamburg legs hold server and application bit-identical, and
fail on all eight points with the vendored half removed.

**§3.5a, as agreed with the Prometheia project on 2026-09-29:** under light
time the instant evaluated is the EMISSION instant, for the elements and for
an equinox of date alike. The light arriving at t left at t − τ, so the whole
state, frame included, belongs to t − τ.

Swiss takes an equinox of date at the OBSERVATION instant instead. Measured
against `libswe.a` directly (astrometric, J2000 ecliptic, JD 2461300.5): the
gap between Swiss's direction and B(t − τ) − E(t) with the equinox at t − τ is
exactly the precession over τ, in every heliocentric equinox-of-date set of
the stock `seorbel.txt`:

| set | body | τ | gap |
|---|---|---|---|
| 18 | Proserpina | 0.460 d | 0.063″ |
| 24 | Kore | 0.303 d | 0.041″ |
| 26 | VEA (a = 80,000 AU) | 462.04 d | 63.70″ |

Prometheia's kind 4 takes the emission instant. Their set-26 answers sit
63.61″ and 63.62″ from the equinox-at-t reading, and their light time is
converged to 4.9e-9 s. So this is not a solver defect on either side; one
side follows the specification and one does not.

**Where this fork stands:** with the `prometheia` source, fictitious bodies
are computed by Prometheia's kind 4 from the stock elements (`ephpromelem.h`)
and are right. With `swiss`, and in `astrolog-ephd`, they follow Swiss.
**Moving this to §1** means changing Swiss's fictitious-body path, in the
copy vendored into Astrolog and in the fork the server links. Vendored code
is the maintainer's decision (asked 2026-09-29).

**Refereed the same day** (`CLIENT_SERVER_REVIEW.md` C2e), against
Prometheia's kind 4, which satisfies B(t − τ) − E(t) to under 3e-9″:

- **Selena (17) and Waldemath (19), Earth-centred: no finding.** Swiss and
  Prometheia agree to 0.001″. The 0.40″ and 3.6″ this entry first reported
  were this project's reconstruction, which built a geocentric orbit wrongly;
  retracted.
- **Vulcan (16): Swiss depends on whether speeds are asked for.** Without
  `SEFLG_SPEED`, Swiss's fictitious-body light time is a straight-line
  extrapolation, x(t) − τ·v(t) (`app_pos_etc_plan_osc()` in `sweph.cpp`),
  which misses the orbit's curvature over τ. That is 0.103″ from Prometheia
  for a body that goes round in 18.5 days. With `SEFLG_SPEED`, Swiss
  re-evaluates the orbit at t − τ and the gap falls to **0.024″**, mostly in
  latitude. Astrolog always asks for speeds, so 0.024″ is what the Swiss path
  shows; its cause is **not established**. Precession over τ explains
  0.0007″.
- **Set 26's full gap is 65.15″:** S6's 63.6″, plus 1.457″ from the agreed
  kind-4 mean-anomaly rule, which advances an M written as "0.0 + 0.0·T" at
  the Gaussian mean motion, where Swiss holds it fixed. A 56,000 km distance
  difference (4.7e-9 relative) on the same body is noted and unexplained.

### 2.14 A sidereal node or apsis carries the nutation in longitude — +12.8″ on 1990-06-16, up to 17.4″

**FIXED 2026-09-29, in the fork (ts.18, G30) and in the copy vendored here.**
Found by the first run of `tools/ephsrv-prometheia.sh`, Astrolog's server
source against Ephemeris Prometheia's daemon: every body agreed to 0.02″
except the sidereal North and South Node, 12.84″ apart. Their answer matched
the fork's `swe_calc` (285.087414 against 285.087379); Astrolog's local answer
did not (285.090941).

`swe_calc()` sets `SEFLG_NONUT` whenever `SEFLG_SIDEREAL` is set
(`plaus_iflag()`), so a sidereal position is the tropical mean of date less
the ayanamsa. `swe_nod_aps()` has no such line, so its sidereal node or apsis
was the tropical TRUE of date less the mean ayanamsa: the whole of Δψ on top.
Measured on the fork's library, mean and osculating, all four points of the
Moon, Mars and Jupiter: +12.823″ on 1990-06-16, +17.433″ on 1900-01-01, 0.000″
from `swe_calc(SE_MEAN_NODE)` after the fix. Not a definition difference: the
sidereal planets beside the node, and `swe_calc`'s own node, carry no Δψ, and
nothing in a zodiac fixed to the stars moves with the equinox's nutation.
Upstream behaves the same way (fork UPSTREAM-BUGS.md 21). Both halves
called `swe_nod_aps()` and both carried it: `astrolog-ephd` answered a
true-of-date sidereal perigee at 54.415779 on the wire where Prometheia said
54.412179 (before the fix); with ts.18 it says 54.412217, and 285.087414 for
the mean node against their 285.087410. It was invisible to every
same-engine gate because the two halves were wrong together.

## 3. Divergences deliberately DECLINED

### 3.1 The Gaussian constant's truncation

Swiss carries `k` truncated to ten significant figures in degrees per day,
1.446e-12 relative. It enters only through the mean motion and reaches
0.3 mas in a case contrived to accumulate 173 orbits. **Left alone on
purpose:** the constant is upstream's, and changing it would make this the
only Swiss consumer that disagrees with the rest about where a Hamburg
point is. The durable half was published instead, as an amendment to the
kind-4 drop: derive `k` from the radian value at full double precision
rather than carrying a rounded decimal in your working units.

---

## 4. Open: differences neither side can yet adjudicate

Listed because they are real and measured, but with no outside reference
saying who is right. They are NOT §1 entries: this fork is not claiming to
be more correct, only different.

### 4.1 The sidereal zero point on the invariable plane — FIXED 2026-09-18

**Fixed.** The drop was approved on both sides and this server now computes
A.8's planes 1 and 2 itself rather than delegating them to a Swiss sidereal
mode. Prometheia confirmed their construction is the same: ICRF → the mean
ecliptic and equinox of t0 → rot3(A0), plane 1 that frame, plane 2 its
projection onto the invariable plane.

**The correction applied is 31.508″ for Fagan/Bradley**, against the 31.469″
this entry predicted and the −31.51″ the other engine measured independently
between the two servers. The remainder is the ~20 mas frame bias: our
construction lives in Swiss's mean equinox and ecliptic of J2000, theirs starts
from ICRF.

**It read 28.196″ first, and the 3.3″ gap was a defect rather than a
reference artefact.** `swe_get_ayanamsa_ex` at t0 answers the **true**
ayanamsa, the arc from the *true* equinox; §3.5a wants the zero point's
longitude on the **mean** ecliptic and equinox of t0, which is that value less
the nutation in longitude at t0. Putting the true value on a mean frame moves
the origin by Δψ(t0) — −3.311″ for Fagan/Bradley, +16.777″ for Lahiri,
+17.346″ for Raman — so it is zodiac-dependent and looks exactly like the
defect this entry exists to fix. `SEFLG_NONUT` on that one call is the whole
correction.

**What caught it was a regression, not the new behaviour.** Plane 1 had agreed
with the other engine to 0.003″ while Swiss computed it, and taking it in-house
moved it by precisely Δψ(t0). Their cross-test found that within an hour. The
check that now holds it needs neither engine: **this server's in-house plane 1
reproduces Swiss's own `SE_SIDBIT_ECL_T0` plane 1 to 0.0000″** at 1900, 2000
and 2026, which is the anchor convention asserting itself against the
implementation it replaced.

**Two defects were found by the fix's own nets rather than by inspection.**
A node under a sidereal fixed plane was still being handed `SEFLG_J2000`,
because the §4.2 guard was keyed on the request's flags and switched off
whenever the sidereal path was active — so Swiss's third point went into every
fixed-plane chart carrying a node. The suite leg caught it by asserting the
server/local divergence is *an origin shift and nothing else*: a node had moved
in **latitude**, which an origin shift cannot do. And the same leg's first two
drafts partitioned objects by index range, which was wrong twice — house cusps
are not the only points Astrolog computes for itself. It partitions by whether
the object moved instead, and asserts both halves.

Sidereal plane 2 (A.8's invariable plane). Both engines' planes coincide and
longitudes differ by a constant: **−31.51″ under Fagan/Bradley, −30.42″ under
Lahiri** as the cross-test measured it.

**What decides it**, and it needs nothing from the other engine. Two coordinate
systems on the sky differ by exactly one rotation, and a z-x-z rotation has
three angles. Fitting all three from this server's own plane-0 and plane-2
output over six stars spanning latitude −39.6° to +61.7° recovers an
inclination of **1.5787010°** — Swiss's own invariable-plane constant to seven
digits — and explains all twelve observables to **rms 0.00000″**. So the planes
are not in dispute and the entire disagreement is the third angle: where
longitude starts.

Evaluating that rotation at the one direction whose answer is fixed by
definition — the zodiac's own zero point, sidereal longitude 0 on the ecliptic
of t0 — gives what our plane 2 calls it:

| zodiac | ayanamsa at J2000 | our plane-2 longitude of the zodiac's zero point |
|---|---|---|
| Fagan/Bradley | 24.7365° | **+31.4685″** |
| Lahiri | 23.8563° | **+30.3904″** |
| Raman | ≈22.4° (derived from the fit) | **+27.5764″** |

Under any reading that carries the zero point as a **direction** that column is
0 by construction. Prometheia answers 0; these reproduce the independently
measured server-to-server offsets to 0.04″.

**The number depends on the zodiac, and that is the argument.** A plane does not
know which ayanamsa was requested. Ours puts a different sky direction at 0° for
each one and never the one the zodiac names, so the origin is not tied to the
sky at all — it is tied to the equinox, and where it lands is a by-product of
how far that ayanamsa happened to have moved. Consistent with Swiss walking the
arc **in the plane** from the projected equinox rather than on the ecliptic
before projecting (predicts 32.23″ and 31.06″ against 31.47″ and 30.39″; the
0.7″ residual is anchor-epoch handling and is not claimed to be explained).

**Why the zodiac's direction is the invariant.** A sidereal zodiac is defined by
a direction in the sky, and the registry's own token names say so: `true-citra`
is Spica at 180°, `aldebaran-15tau` is Aldebaran at 45°, `galcent-0sag` is the
galactic centre at 240°. Lahiri and Fagan/Bradley are numerical fits to
statements of the same kind. The arc from the equinox is the *derived* quantity
— recomputed for every instant as the equinox precesses, different tomorrow. A
reference plane is a choice of how to *measure* directions and may not change
*which* direction a zodiac starts at, any more than a frame change may answer a
different body (§4.2's principle, reached separately).

**This supersedes the earlier reasoning** in this entry, which declined §1 for
want of "an argument from the physics". The argument is above and the
measurement is reproducible: `tools/sidplane-origin.py`.

**STILL OPEN: Astrolog's own local Swiss path.** The server computes A.8's
planes itself; `calc.cpp` still delegates them to Swiss, so the *application*
carries the old plane-2 origin while the *server* has the new one — about
31.5″ apart on a `-Ys` chart. The suite's "sidereal on the solar system plane"
leg measures that gap rather than hiding it, and requires it to be an origin
shift and nothing else, so it cannot drift unnoticed. `ephsrv/ephsidplane.h`
exists so the fix is the same rotation rather than a second copy of it.

**CLOSED for the bodies, and then the STARS turned out to be a separate half,
closed 2026-09-18.** `FSwissPlanet()` took the new origin; `FSwissStar()` did
not. It handed `SEFLG_SIDEREAL` with sid mode `SE_SIDBIT_SSY_PLANE` straight to
Swiss, so in one `-Ys` chart **the stars used Swiss's plane-2 origin and the
planets used ours** — 31.47″ apart on Aldebaran at J2000, in longitude alone,
the latitude identical to the last digit. A chart has to be internally
consistent before it is accurate.

Nothing saw it because nothing compared a star against anything but Swiss asked
the same way: the numeric oracle asked Swiss exactly what `FSwissStar()` asked,
so it agreed; `tools/ephsrv-golden.sh` has no star legs; and the
server-versus-local leg casts bodies, with the stars restricted by default. **A
scenario added to that leg passed with the bug deliberately put back**, because
clearing the restriction did not make the scenario cast a star — so it was
thrown away rather than tuned, and the check moved to the oracle group where a
number can be held against something outside this repository.

The net is **Ephemeris Prometheia's own plane-2 longitudes** (`510e1ab`):
Aldebaran, Polaris and Spica at three instants, geocentric apparent, from a
cleanroom engine sharing no code, catalogue or ephemeris with this one. Three
declinations on purpose — +66°, −3.6° and −4.5° — because an origin shift is
the same arc everywhere and a wrong *plane* would not be. Our fixed path sits
within **0.04″** of theirs; with the fix removed the check reports **31.511″ in
longitude and 0.019″ in latitude**, identically for all three.

**What makes it more than a one-line change, found by reading before writing
it.** Astrolog's sidereal handling is not in one place, and the pieces
interact:

- `space[]` holds **tropical rectangular** coordinates; `planet[]` is the
  longitude with `is.rSid` added by `ProcessPlanet()`.
- `ProcessPlanet(ind, aber)` computes `ang - aber + is.rSid`, so passing
  `aber = is.rSid` **cancels** the addition. Several call sites use that idiom
  to mean "already applied, do not apply again", and a reader who does not
  notice will double-count or zero out the zodiac.
- The re-centring paths (`fMoonMove`, the star-magnitude distances) re-derive
  a longitude from `space[]` *after* the fact, so they apply the zodiac a
  second time through that same idiom.
- **Houses are Astrolog's own arithmetic** and take `is.rSid`, a flat ayanamsa
  subtraction. They are not served by any ephemeris source, which is why the
  suite leg finds the cusps bit-identical between server and local and only
  the bodies moved. Whether a fixed plane should move the cusps at all is a
  separate question this entry does not answer.
- `is.rSid` also carries the user offsets `us.rZodiacOffset` and
  `us.rZodiacOffsetAll`, which have nothing to do with the plane.
- The Matrix backend sets `is.rSid` of its own accord (`matrix.cpp`), so the
  non-Swiss path has to keep working unchanged.

None of that makes the change hard, but it makes it a change to five places
that must agree, in code every chart runs, for an option spelt `-Ys`. It is
recorded here rather than attempted at the end of a long session.

**A second defect, fixed by the same change.** Sweeping all 47 registry zodiac
tokens on planes 0, 1 and 2: **16 returned the plane-0 answer bit-identically
for both `sidplane=1` and `sidplane=2`**, with no error — `b1950`, `j1900`, `j2000`,
`true-citra`, `true-mula`, `true-pushya`, `true-revati`, `true-sheoran`,
`galcent-0sag`, `galcent-cochrane`, `galcent-mula-wilhelm`, `galcent-rgilbrand`,
`galequ-iau1958`, `galequ-mula`, `galequ-true`, `galalign-mardyks`.
`ephswiss.h:165` sets `SE_SIDBIT_SSY_PLANE` for every token and Swiss declines
to honour it for these sixteen. These are exactly the star- and frame-anchored
ayanamsas, the ones whose definitions are most explicitly directions, so a plane
change genuinely must move them. Answering a different plane than the one asked
for is a protocol violation either way: A.8 is a request field, and a field the
server cannot honour is `kOErrUnsupported`, not a different answer. Both defects
have one fix — if the zero point is a projected direction, the plane transform
is our own arithmetic rather than a Swiss sidereal mode, and it then works for
all 47 tokens instead of 31. A zodiac whose zero point cannot be constructed
— the star- and galactic-anchored ones, whose zero point is defined at the
*instant* rather than at an epoch and which §3.5a's sentence does not cover —
now answers `kOErrUnsupported` on planes 1 and 2 rather than a plane-0 row.
Both projects read the sentence as applying to epoch-anchored zodiacs only, and
a clause for the others is a text drop neither maintainer has been asked for
yet.

**Nets.** `tools/sidplane-origin.py` is the gate, and it needs no oracle:
planes 1 and 2 are both fixed frames counting from the same zero-point
direction, so the rotation between them must carry **no origin offset at all**.
Measured **0.0000″ over four zodiacs at rms 0.00000″**. Its earlier form
measured against plane 0 and reported a 13.94″ residual that looked exactly
like a bug; that was the nutation, and a reference that moves for reasons of
its own cannot measure anything. Three golden-gate legs were **removed**, with
the reason recorded there: they compared bit-exact against the Swiss the defect
came from, so they necessarily mismatch now, and a leg that must differ does
not belong in a gate whose contract is bit-exactness. Plane 0 is untouched and
still bit-exact, which is the leg that matters.

### 4.2 Nodes in a J2000/ICRF frame — FIXED 2026-09-18

**§3.5a as amended:** a node lies on the mean ecliptic of date; the profile's
frame gives the coordinates it is expressed in and does not change which point
it is. Approved by both maintainers; Prometheia implemented it in their
`18f84ac`, this server in the commit carrying this entry.

Their maintainer's reasoning was astrological rather than geometric, and is the
better one: **the node of date is where eclipses fall**, which is what an
astrologer means by the node, and Uranian orbs are tight enough that a
frame-dependent node would move pictures.

**What was wrong.** `eph_srv.cpp` passed the profile's frame flags straight to
`swe_nod_aps`, and Swiss handed a fixed frame answers a **third point** —
neither reading. Measured by fitting the date→J2000 rotation from five ordinary
bodies (every direction takes the same rotation, so it fits to rms 0.00000″)
and asking whether the node follows it:

| epoch | node of date | rotated into J2000 | was answered |
|---|---|---|---|
| 1800 | lon 33.246026 | lon 36.038513, lat **+61.358″** | lon 36.038516, lat **+10.013″** |
| 1900 | lon 259.156463 | lon 260.553025, lat **−46.882″** | lon 260.553025, lat **−0.884″** |
| 2100 | lon 350.910313 | lon 349.513118, lat **+4.191″** | lon 349.513118, lat **−3.208″** |

The longitudes agreed to 0.003″, so the longitude really was the of-date node's,
precessed; the latitudes did not, and at 2100 not even in sign.

**The fix.** The node is computed on the mean ecliptic of date and rotated here,
through `swi_precess` — *the same precession `swe_calc` gives the bodies*. That
property is the point, and it is Prometheia's criterion: a J2000 chart has to be
internally consistent, and a precession model reimplemented here would disagree
with our own planets before it disagreed with anyone else's. `swi_precess` is
linkable in both Swiss copies and this codebase's shared core has always called
that family (`swi_epsiln`, `swi_nutation` in `calc.cpp`), so it is an
established kind of call rather than a new dependency — **no fork release was
needed**, which is where this entry expected to end up.

**Frames 0 and 1 are untouched, and that is measured rather than assumed.**
Nutation rotates the *equator*, not the ecliptic, so a point on the mean
ecliptic of date lies on the true ecliptic of date too. Asking Swiss for the
node both ways and comparing gives the same numbers to every digit, so only
frames 2 and 3 were ever affected.

**Net:** `tools/node-frame-probe.sh` piped to `tools/node-frame-fit.py`, which
now exits nonzero. It is assumption-free: it derives the rotation from the
*bodies* and requires the node to follow it, to 0.001″. **0.00000″ after the
fix, 51.345″ before it.** The golden gate could never have caught this — it
compares bit-exact against the same Swiss the defect came from, and it passes
149 comparisons either way.

**One trap, recorded because it produced a plausible wrong answer.**
`swi_polcart_sp`/`swi_cartpol_sp` work in **radians**; `swe_nod_aps` answers in
degrees. The first build fed degrees to them and put the 1800 node 34° from
where it belongs — far enough to be obvious, but the same mistake on a smaller
angle would not have been.

### 4.3 Planetary mean nodes and apsides — 60″ to 3,300″

Swiss takes mean nodes and apsides for Mercury–Neptune from the planetary
theory **VSOP87** (published manual, "Mean positions"). Prometheia fits
theirs to **DE440**. The same page anticipates the disagreement: it says
NASA's DE200-fitted mean elements are not used — 250-year validity, linear
rates only, not based on a planetary theory — and states that "the
differences between the DE200 and the VSOP87 mean elements are
considerable."

Two published sources, not a defect on either side.

### 4.4 Vega's distance rate — one radial velocity, two vintages of one catalogue

**DIAGNOSED 2026-09-20, hours after it was recorded: it is a catalogue
radial velocity and nothing else.**

`sefstars.txt` line 951 gives Vega `alLyr` a radial velocity of
**−20.6 km/s**. The Prometheia project reads **−13.5 ± 0.4** (SIMBAD,
HIP 91262, quality C), with the Bright Star Catalogue's field for HR 7001
independently at −14. Their derivation predicted ours at −20.60 before
either side looked it up, from the observer's projection measured on
Sirius (−5.5 catalogue both sides, −6.550 ours and −6.551 theirs, 0.001
km/s apart) — so the projection is not in dispute and the whole 60% is
the catalogue line.

**And it is not two sources disagreeing.** `sefstars.txt`'s own header
says it was "updated with data from the SIMBAD Astronomical Database" on
11 Jan 2006, 22 May 2016 and 4 Jan 2018. Theirs is current SIMBAD. Same
database, different vintages — and −20.6 is a real published value for
Vega, which is a pole-on rapid rotator whose measured radial velocity has
a wide literature spread. Neither number is wrong; one is older.

*Parked on both sides, symmetrically.* The Prometheia project's record is
`68ab841` on `initial` — their section retitled "Vega: one database at two
vintages" after this file's header corrected their "source difference"
framing, and parked for the same reason given here.

*Not adjudicated and not changed here.* Editing it would edit a shipped
catalogue file against its upstream, which is the maintainer's call, and
the resolution is a re-query rather than an argument.

**How Sirius separated the two possibilities, which is the method worth
keeping.** A distance-rate disagreement can be a rate column or a
catalogue line, and one star cannot tell them apart. Sirius can:

| | reported | differenced from its own distances |
|---|---|---|
| Sirius, ours | −3.655958e-03 | −3.783623e-03 |
| Sirius, theirs | −3.783236e-03 | −3.783097e-03 |

Our *differenced* Sirius agrees with theirs to five digits while our
*reported* one does not — so Sirius is [§2.12](#212), a rate column. Vega's
differenced disagrees too, so Vega is not. Two stars, four numbers, and
the two defects come apart. Found by reading them, not by a tool.

**And the second method, which is what made the answer checkable rather
than merely agreed: derive the disputed value from geometry BEFORE
looking it up.** A control star — Sirius, where both catalogues carry the
same radial velocity — fixes the observer-motion projection; subtracting
it from the other side's measured rate predicts what their file must
hold. The prediction was −20.60 and the file says −20.6. Neither side had
to take the other's word for a number in a tree it cannot read, and a
mismatch would have been a finding rather than a stalemate. Worth reaching
for whenever two implementations disagree and each can see only its own
inputs.

**Why a radial velocity reaches the wire only here**, which is the reason
every position leg was always going to be green: direction is proper
motion and parallax, distance is parallax alone, and radial velocity
moves neither. It enters the distance RATE and nothing else. So a
quantity both engines report self-consistently and differently from each
other passes a positions comparison and a self-consistency comparison
both — the gap named below, exactly.

### 4.4a The instrument gap this fell through — CLOSED 2026-09-30

**CLOSED 2026-09-30 by `tools/star-rates-xengine.py`**, which compares two
engines on star RATES: this server's differenced rates against Prometheia's
analytic ones, twelve stars, five epochs, four profiles, with a `--selftest`
of its grading (a control, an injection per leg, and the ratchet on the list
of catalogue disagreements below). It is by hand, like the gates that need
the other project's build. The reason given below for leaving it unfilled --
that Horizons does not serve stars -- is still true, and is why the check is
against an engine that does not difference rather than against a referee. What
follows is the entry as it stood.

The diagnosis above closes the Vega question and leaves this one exactly
where it was. Geocentric Vega, JD 2415020.5, h = 1/1024 d, f64, AU/day:

| | reported | differenced from its own distances |
|---|---|---|
| this server | −1.160224e-02 | −1.135381e-02 |
| theirs | −7.253626e-03 | −7.253885e-03 |

**Both columns disagree, by about 60%**, which is the part that makes this a
catalogue-or-model question rather than a rate-column one: the *differenced*
figures come from each engine's own answered positions, so the two engines
disagree about how Vega's distance CHANGES WITH TIME, not merely about what
they report for its rate. Ours is 1.58e6 AU at that instant; theirs is not
recorded here. Radial velocity, parallax, or the epoch the catalogue line is
propagated from would all produce this shape. No outside reference has been
consulted, so neither side is claimed right.

**Why no gate of either project reports it, which is the reusable part.**
`ephsrv-rates.sh` grades **a server against itself** — its stated oracle is
"the server's own positions", deliberately, so that it needs nothing
external. That makes it structurally incapable of seeing a disagreement with
another engine, however large: both of the rows above are internally
consistent to within their own tolerances. And the cross-engine leg that
*does* compare the two servers compares **positions**, where Vega agrees.
One instrument compares two engines on positions; the other compares one
engine with itself on rates; the gap between them is exactly this.

A third instrument would be needed -- two engines compared on *rates* --
and neither project has one. **It stays unfilled for a stated reason**: a
rate disagreement between two engines needs an outside reference, and
Horizons, the anchor the other cross-engine legs lean on, **does not serve
fixed stars**. So the one class of object where this gap exists is the one
class the usual referee cannot adjudicate.

That the Vega case was solved anyway, by reading four numbers across two
stars, is not an argument that the gap does not matter -- it is what
having no instrument looks like when someone happens to look.

*See also* [§2.12](#212), where the same Vega row sits above its
quantisation floor on this side, so it is model rather than noise.

### 4.4b More catalogue lines the two engines read differently — measured 2026-09-30, CLOSED the same day

Found by the star-rate instrument (4.4a), which grades distance rates only
for the stars whose catalogues agree. The distance rate is the radial
velocity plus the observer's motion, so a disagreement of a few km/s in the
column is a disagreement in the catalogue line. Geocentric, J2000, ours minus
theirs, in km/s, before the refresh:

| star | difference | ours then | SIMBAD, queried 2026-09-30 |
|---|---|---|---|
| Vega | −7.10 | −20.6 | −13.5 (quality C, 2004A&A...420..183A) |
| Toliman | +7.29 | −22.6, but placed from Rigil Kentaurus (−15.3) | −22.586 (its own line) |
| Regulus | +5.18 | +5.9 | +0.72 (2020AJ....160..120J) |
| Spica | +4.31 | +1 | −3.31 (2023ApJS..266...11B) |
| Procyon | +1.31 | −3.2 | −4.51 (2020AJ....160..120J) |

**Their answer, the same day:** every difference equals the difference between
the catalogues' radial velocities; theirs are SIMBAD, quality A-C, pinned
2026-09-17; the projection agrees. **SIMBAD confirms them, and ours were the
older vintage**, as Vega's always was (4.4). Ours were re-queried and
**refreshed at the maintainer's word**:

* `sefstars.txt`: Regulus, Spica, Procyon and Vega radial velocities as above,
  in every one of their lines (Regulus, Spica and Vega each appear under two
  names), with a dated note in the file's header. **The header note once had
  a blank line in it, which the fork's parser accepts and upstream's `swetest`
  rejects as "damaged at line 72"** -- caught by the swetest oracle's star legs
  (`tools/swetest-oracle.sh`), which is what they are for.
* **Spica cannot be corrected by the file at all.** `swe_fixstar2()` answers
  the name "Spica" from a record built into `sweph.c` (it serves
  `SE_SIDM_TRUE_CITRA`) and never reads the catalogue for it, so the file edit
  changed nothing and the difference stayed at +4.31 km/s until the fork's
  record was corrected (fork ts.19, G31, `UPSTREAM-BUGS.md` 22; also the
  vendored `sweph.cpp`). It moves the true-Citra ayanamsa by up to 0.014
  arcsec in the golden baseline: a radial velocity reaches a position only
  through perspective acceleration, which is second order in time. The other
  built-in records were compared: Pushya and Mula are current.
* **Toliman was not a catalogue line at all.** Its own line (−22.6) was
  right and is what SIMBAD gives; the server and the application place alpha
  Cen B from A's line plus the relative orbit, so B arrived with A's distance
  and A's radial velocity, 7.3 km/s away. B now keeps its OWN distance through
  the placement (`EphStarOrbApply()`'s `rOwn`, in the shared header, the
  server's row and its stencil), so its distance rate is B's own. The two
  distances differ only by the radial drift, since the parallax is one number.
* After all of it, `tools/star-rates-xengine.py` reports **every star
  agreeing to 1.2e-10 relative** in distance rate, with its list of catalogue
  disagreements empty.

**The machine's own `/swe/sefstars.txt` was the stock 2018 file** ("last modified
26-oct-2018"), in which alpha Cen is ONE star, `alCen`, and Toliman an alias of
it -- so a run under `-i nrvate.as`, whose `-Yi1` is `/swe`, never saw the
refreshed catalogue and never got alpha Cen B or its orbit correction, and the
new Toliman leg of the live-parity suite group failed there by 11.6" while
passing under `-Yi1 ephem`. Backed up as `/swe/sefstars.txt.2018-orig` and
replaced by the repo's file (a superset: the only names it lacks are the old
`alCen` aliases). A user whose path finds an old stock file first gets the same
silent loss; that is the data directory's, not a defect to detect here.

**Alpha Centauri's parallax** was the other difference, and it is now the
system value of **Akeson et al. 2021 (AJ 162, 14): 750.81 ± 0.38 mas** for
both components, from SIMBAD's record for the system and the same paper the
orbit correction takes its masses from (2.4). It replaces Hipparcos 1997's
742.12. This entry once said the orbit-derived value was 747.17 mas (Kervella
et al. 2016), quoted from memory; **that was not checked and SIMBAD's
current system value is 750.81**, so the reference changed. Prometheia serves
754.9 mas for Rigil Kentaurus and **797.1 mas for Toliman** (Gaia DR3
single-star values for a bright binary, two stars of one system 14,000 AU
apart in their distances); they consider it closed, with a model limit of
about 0.7" per century and a distance effect of at most 0.05" on Toliman.
Moved by the refresh: the apparent position of a component by up to the annual
parallax times 1.2%, 9 mas.

### 4.5 Nessus — two orbit solutions 6.7″ apart, inside JPL's own 3σ

**Measured 2026-09-29.** Geocentric apparent ecliptic of date, JD
2461300.5 (2026-09-17 0h UT):

| | longitude | latitude |
|---|---|---|
| JPL Horizons (JPL#10) | 351.4540634 | −10.5605025 |
| Prometheia (SBDB catalog) | 351.4540781 | −10.5605096 |
| Swiss `ephem/se07066.se1` | 351.4522177 | −10.5608205 |

Upstream `swetest` over the same file gives Swiss's row to the last
digit, so Astrolog's integration is not in it: this is the data file
against JPL's orbit. The other 67 numbered Object Selections bodies agree
between the two sources within 0.77″ (Vesta the worst).

**Not adjudicable from here, and the reason is JPL's own:** orbit 10 was
fitted to 111 observations from 1993-04-26 to **2009-09-28**, and
Horizons gives the position's 3σ as **5.7″ in RA and 4.1″ in Dec**. The
gap is the size of the uncertainty. Prometheia agreeing with Horizons is
one orbit agreeing with itself, not a second opinion: its catalog is
SBDB. The Swiss file was built 2026-03-12 and may carry a different fit.
A recent astrometric observation would decide it; neither side has one.

What holds it: the suite's `prometheia` group asks every numbered Object
Selections body of the Prometheia source and requires 1″ against Swiss,
with Nessus the one named exception at 10″ citing this entry.

### 4.6 Apparent positions from the Solar System's barycentre — SETTLED 2026-12-12: JPL bends the light, as Prometheia does

Astrolog's default is right and Swiss leaves the effect out. Measured
15 June 1990 12:00 UT, `-h 1 -Yh`:

| | Swiss | Prometheia | either, true positions (`-YT`) |
|---|---|---|---|
| Mars | 26Aqu22′57″ | 26Aqu22′48″ | 26Aqu23′15″, the same |
| Saturn | 21Cap07′51″ | 21Cap07′46″ | 21Cap07′57″, the same |
| Earth | 24Sag08′21″ | 24Sag08′19″ | 24Sag08′41″, the same |

Stars differ by up to 19″. Heliocentric charts agree to the arcsecond.

The difference is the Sun's bending of light. JPL Horizons, seen from the
barycentre (`500@0`, "airless apparent" against "astrometric"), applies it:
Mercury to Pluto at six dates from 1990 to 2023, 54 positions. Without the
bending Prometheia is JPL's astrometric place to 0.0000″ in all 54. With it,
it is JPL's apparent place to 0.001″ in 42, Mars's 9.338″ above among them.

The other 12 have the Sun in the way. The barycentre is within about two
solar radii of the Sun's centre, so the Sun covers much of the sky there, and
behind it there is nothing to observe: JPL gives 0 for some and the untapered
formula for others (up to 21″), Prometheia its taper (at most 2″).

Swiss, when it is the source chosen, is left giving Swiss's answer.

## How to add an entry

An entry earns its place by **measurement against something outside this
project** — an independent engine, JPL Horizons, a textbook formula
implemented from the text. "Swiss looks wrong to me" is not an entry.

State the numbers, name the probe, say where in the code the divergence
lives, and make sure a gate fails if the divergence is silently reverted.
If the entry is in §2, say plainly what it would take to move it to §1.
