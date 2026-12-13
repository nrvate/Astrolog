@AD800  ; Astrolog settings for the suite's second configuration.

; What a user who has changed a great deal has saved, with nobody's name,
; place or birth data in it. The shipped astrolog.as is one configuration:
; "run-qt-tests.sh -i tools/test-settings.as" is a second one, and tools/
; check.sh runs it in its full mode. It names no ephemeris folder on
; purpose -- the caller passes -Yi1 -- so it loads on any machine.

-n  ; Chart for the current moment, so nothing prompts.

; More bodies than one answer window. The live server tests allow five
; objects a request, and prometheiad holds four computed answers unread: a
; cast of these needs six requests (measured), where the shipped settings
; need four. A "busy" answer taken for a dead window failed only here.
-YR 0 10   1 0 0 0 0 0 0 0 0 0 0    ; Planets
-YR 11 21  0 0 0 0 0 0 0 0 0 0 0    ; Minor planets
-YR 22 33  0 1 1 0 1 1 0 1 1 0 1 1  ; House cusps
-YR 34 42  0 0 0 0 0 0 0 0 0        ; Uranians
-YR 43 51  1 1 1 1 1 1 1 1 0        ; Dwarfs: Orcus alone
; The other dwarfs stay out. The live tests hold the Swiss files and
; prometheiad to 1" in 1900, where those bodies differ by more (Pholus 26",
; Gonggong 7", Haumea 4").

; Object slots that are not what their names say: a renamed one that is a
; midpoint, and two more midpoints.
-YD 34 "S/M"
-Fm 18 1 2
-Fm 19 1 2
-Fm 34 1 2

; Aspects: a restricted list, changed angles and tight orbs.
-RA1 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24
-A 9
-YAo 1 5   5 5 5 5 5
-Aa 20 22.5
-Aa 21 67.5
-YAm 43 51  1.5 1.5 1.5 1.5 1.5 1.5 1.5 1.5 1.5

; Displays a test must not assume the default of.
-c Porp
=b0
=Yt
=YO
:w 0
:d 48
:v3 1
=Xv0
=Xt
=Xl
:Xw 1260 1260
:Xs 200
:XS 150
:XI0 25 1

; An AstroExpression hook, macros and their menu names.
-~ma "Lt Abs @z 1.0"
-M0 1 "-x 1"
-M0 2 "-x 48"
-M0 3 "-R0 Sun Moo Mer Ven Mar Jup Sat -c Whole"
-WM 1 "Harmonic 1"
-WM 2 "Harmonic 48"
-WM 3 "Classical planets"

; The interface: a long name in the chart font, and its size.
-WF "Bitstream Vera Sans Mono" 18
=WFa

; Not "=X": a console run of this file would open a window on the desktop of
; whoever ran it. The caller asks for graphics where it wants them.
