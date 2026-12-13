# Astrolog (Version 8.00) File: Makefile (Unix version)
#
# IMPORTANT NOTICE: Astrolog and all chart display routines and anything
# not enumerated elsewhere in this program are Copyright (C) 1991-2026 by
# Walter D. Pullen (Astara@msn.com, http://www.astrolog.org/astrolog.htm).
# Permission is granted to freely use, modify, and distribute these
# routines provided these credits and notices remain unmodified with any
# altered or distributed versions of the program.
#
# First created 11/21/1991.
#
# This Makefile is included only for convenience. One could easily compile
# Astrolog on most Unix systems by hand with the command:
# % cc -c -O *.cpp; cc -o astrolog *.o -lm -lX11
# Generally, all that needs to be done to compile once astrolog.h has been
# edited, is compile each source file, and link them together with the math
# library, and if applicable, the main X library.
#
NAME = astrolog
# The source list lives in one file for every build; see the header
# there before adding a source.
include Makefile.srcs
# Where the objects go. EMPTY by default, so an ordinary build puts them
# in the repo root exactly as it always has and every existing recipe,
# script and habit is unaffected. An alternate configuration sets it and
# gets a directory of its own.
#
# That is not a tidiness feature. tools/asan-sweep.sh and
# tools/ubsan-sweep.sh build this same core with overridden CPPFLAGS, and
# with nowhere else to put the result they had to borrow the repo root
# and then "make clean-console" it -- before the run, after it, and again
# on an EXIT trap. Three consequences, all of them bad and all of them
# now gone: ./astrolog was deleted while a sweep ran, so anything else
# started against it failed confusingly (CLAUDE.md warns about exactly
# this, and it is the "two sessions in one tree" hazard); a full console
# rebuild was needed afterwards to undo the cleaning; and no two sweeps
# could ever run at the same time. Makefile.qt has had OBJDIR all along
# -- the Qt6 builds are just "OBJDIR=obj-qt6" -- so this only brings the
# plain makefile level with it.
OBJDIR =
objdir = $(if $(OBJDIR),$(OBJDIR)/,)
OBJS = $(patsubst %.cpp,$(objdir)%.o,$(SRC_CORE) $(SRC_GRAPHICS) $(SRC_SWISS))


# If you don't have X windows, delete the "-lX11" part from the line below:
# If not compiling with GNUC, delete the "-ldl" part from the line below:
# -pthread for the animated GIF writer's std::thread (xdevice.cpp). glibc
# 2.34 and later need nothing; older ones fail at run time without it.
LIBS = -lm -lX11 -ldl -pthread -s
# -std=gnu++17 is not decoration. calc.cpp uses class template argument
# deduction ("Borrow bciCore(ciCore);"), a C++17 feature. g++ 11 defaults
# to gnu++17 so this build happened to work, but Makefile.win relied on
# the same accident and mingw g++ 10 defaults to gnu++14 -- which is how
# the Windows build went 62 commits without compiling (work log item 146).
# Saying it out loud is the fix for the class, not just the instance.
CPPFLAGS = -MMD -MP -O -std=gnu++17 -Wno-write-strings -Wno-narrowing -Wno-comment
RM = rm -f

# Ephemeris Prometheia, compiled from the submodule; see Makefile.prometheia.
# The console build's OBJDIR is empty, so its copy of the library gets a
# directory of its own beside the root objects.
PROMETHEIA_OBJDIR := $(if $(OBJDIR),$(OBJDIR)/prometheia,obj-prometheia)
include Makefile.prometheia

# Stamp the plugin state the root objects were built with; the console
# build's OBJDIR is empty, so the stamp lives at the root. See Makefile.srcs.
$(call prometheia-stamp,$(OBJDIR))

# "make" alone builds two binaries on Linux: upstream's X11 one and this
# fork's Qt port, side by side. The maintainer's rule, 2026-09-04.
#
# It used to build only ./astrolog, because ten scripts expected a plain
# "make" to leave ./astrolog behind. That held until "make clean" started
# removing every build (2026-09-01): from then on "make clean && make &&
# ./astrolog-qt" deleted the Qt binary and never rebuilt it -- and before
# then it had been quietly running a STALE one that survived the narrower
# clean. The scripts name their target now ("make astrolog"). Four of
# them MUST: tools/asan-sweep.sh, tools/ubsan-sweep.sh,
# tools/coverage-report.sh and tools/warning_audit.py build with NAME=
# or CPPFLAGS= given on the command line, and make forwards command-line
# variables to every
# sub-make through MAKEFLAGS, so without a target the Qt sub-make would
# build the port under the console binary's name with the console
# binary's flags -- two builds writing the same file.
default: $(NAME) qt

$(NAME): $(OBJS) $(PROMETHEIA_LIB)
	g++ -o $(NAME) $(OBJS) $(LIBS)

# Only reached when OBJDIR is set; with it empty, $(objdir)%.o is plain
# %.o and make's built-in rule compiles as it always has. The order-only
# "| $(OBJDIR)" is what Makefile.qt learned the hard way -- an ordinary
# prerequisite would make every object newer than the directory holding
# it and rebuild the world on each run.
ifneq ($(OBJDIR),)
$(OBJDIR)/%.o: %.cpp | $(OBJDIR)
	g++ $(CPPFLAGS) -c -o $@ $<

$(OBJDIR):
	mkdir -p $(OBJDIR)
endif


# "make clean" cleans everything this tree can build -- eight binaries
# and their object directories, the sanitizer and Qt6 builds included --
# not just upstream's. That is the conventional expectation and it was
# surprising before. (The UBSan build was missing from the list until
# 2026-09-05, so "removes every build" was one short of true.)
clean: clean-console
	$(RM) ephproto_test eph_wsclient
	$(MAKE) -f Makefile.qt clean
	$(MAKE) -f Makefile.qt.test clean
	$(MAKE) -f Makefile.qt.asan clean
	$(MAKE) -f Makefile.qt.ubsan clean
	$(MAKE) -f Makefile.win clean
	$(MAKE) -f Makefile.wcli clean
	$(MAKE) -f Makefile.qt OBJDIR=obj-qt6 NAME=astrolog-qt6 clean
	$(MAKE) -f Makefile.qt.test OBJDIR=obj-qt6-test \
	  NAME=astrolog-qt6-test clean

# Upstream's narrower clean, kept because tools/asan-sweep.sh needs
# exactly it: that script builds with overridden CPPFLAGS into this same
# root directory, so it has to remove the sanitized objects on both sides
# of its run or the next ordinary build fails to LINK. It must not take
# the Qt builds with it -- the sweep already deletes ./astrolog while it
# runs, and doing the same to ./astrolog-qt-test would break the suite for
# anyone running it meanwhile.
clean-console:
	$(RM) $(OBJS) $(OBJS:.o=.d) $(NAME)
	$(RM) -r $(PROMETHEIA_OBJDIR)

# This file is upstream's and builds upstream's binary as $(NAME); this
# fork's Qt port has its own makefiles, reached through the named targets
# below. Each is exactly the command CLAUDE.md documents, and "default"
# above is what "make" alone runs.

qt:
	$(MAKE) -f Makefile.qt

qt-test:
	$(MAKE) -f Makefile.qt.test

qt-asan:
	$(MAKE) -f Makefile.qt.asan

qt-ubsan:
	$(MAKE) -f Makefile.qt.ubsan

# Qt6 is opt-in and is not what this machine builds by default: pkg-config
# finds Qt5, and the three Qt makefiles follow whatever it finds. A
# hand-installed Qt6 sits outside pkg-config's search path, so building
# against it is a matter of saying where -- and that command was run once,
# by hand (commit ee0623e), leaving ./astrolog-qt6 and obj-qt6/ behind that
# no target built and no clean removed. These two targets are that command
# written down, so the Qt6 build is reproducible and cleanable rather than
# an artifact somebody remembers making.
#
# Deliberately NOT part of "all": most machines have no Qt6, and there the
# pkg-config guard would stop the build with a package name, which is the
# right answer to "make all" only if you asked for Qt6.
#
# The -rpath is not optional for a hand-installed Qt6: without it the
# binary links and then dies at startup with "libQt6PrintSupport.so.6:
# cannot open shared object file", because /usr/local/qt6/lib is not on
# the runtime linker path. Measured, not guessed.
QT6_PKGCONFIG ?= /usr/local/qt6/lib/pkgconfig
QT6_LIBDIR ?= /usr/local/qt6/lib
QT6 = PKG_CONFIG_PATH=$(QT6_PKGCONFIG)
# A distribution's own Qt6 needs neither of those: pkg-config finds it on
# its default path and the runtime linker finds its libraries. So both
# variables take an empty override, which is how CI builds this --
# "make qt6 QT6_PKGCONFIG= QT6_LIBDIR=" on a runner with qt6-base-dev
# installed. An empty QT6_LIBDIR must produce no -rpath flag at all
# rather than a truncated one, hence the conditional.
ifeq ($(strip $(QT6_LIBDIR)),)
QT6LD =
else
QT6LD = LDEXTRA=-Wl,-rpath,$(QT6_LIBDIR)
endif

qt6:
	$(QT6) $(MAKE) -f Makefile.qt OBJDIR=obj-qt6 NAME=astrolog-qt6 \
	  $(QT6LD)

qt6-test:
	$(QT6) $(MAKE) -f Makefile.qt.test OBJDIR=obj-qt6-test \
	  NAME=astrolog-qt6-test $(QT6LD)

win:
	$(MAKE) -f Makefile.win

# The console Windows build. Same toolchain as "win", same shared core,
# but it enters at main() rather than WinMain, so it can be driven under
# Wine with no display -- which is what makes the Windows differential in
# QT_CI_PLAN.md item 6.4b cost 20 seconds instead of minutes of window
# driving. It is in "all" because it needs nothing "win" does not.
wcli:
	$(MAKE) -f Makefile.wcli

# The standalone protocol version 4 wire client, which the by-hand gates
# against Ephemeris Prometheia's daemon drive (tools/ephsrv-prometheia.sh's
# houses leg, tools/crosstest-prom.sh). This tree had its own server too,
# astrolog-ephd, until 2026-10-25: prometheiad serves the same protocol,
# and the server went (work log item 289 in QT_GUI_PLAN.md). Not in "all":
# it wants OpenSSL's headers, which nothing else here does.
eph_wsclient: ephsrv/eph_wsclient.cpp ephsrv/ephproto.h
	g++ -std=gnu++17 -O2 -Wall -I ephsrv -o $@ ephsrv/eph_wsclient.cpp \
	  -lssl -lcrypto

# The protocol version 4 codec against its conformance fixtures
# (EPHEMERIS_PLUGINS_PLAN.md 3.9). The codec is header-only, so make check
# runs it on any checkout, under AddressSanitizer and UBSan: the truncation
# sweep in it is
# only a memory-safety check with a sanitizer behind it.
ephproto_test: ephsrv/ephproto_test.cpp ephsrv/ephproto.h ephsrv/ephswiss.h
	g++ -std=gnu++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	  -fno-sanitize-recover=all -I ephsrv -I . -o $@ ephsrv/ephproto_test.cpp

# Every build this fork has, in the order the pre-commit checks want them.
all: $(NAME) qt qt-test win wcli

# What CI used to run on every push, now that it runs only on a tag:
# generated tables, audits, builds, the suite, the assertion scripts.
# tools/check.sh says what it leaves out and why.
check:
	tools/check.sh

# The same list plus the two extra toolchains, a second run of the whole
# suite against Qt6, and the slower audits. Minutes rather than seconds,
# so it is what a release wants and not what an edit wants.
check-full:
	tools/check.sh full

# "make install" installs Astrolog the way a Unix program is installed:
# the two binaries in $(PREFIX)/bin, and everything they read -- the
# ephemeris and Ephemeris Prometheia's data in ephem/, the atlas, the
# fonts, the shipped astrolog.as, the help text -- in
# $(PREFIX)/share/astrolog. The installed copy needs nothing from this
# checkout, which can be moved or deleted afterwards.
#
# That works because of GetDataDir() (io.cpp): the program's data is the
# executable's own directory when that holds ephem/ -- this checkout, the
# Windows package, the macOS app -- and otherwise ../share/astrolog/ from
# it. A bare "astrolog" typed at a prompt is looked up on PATH to find
# that directory (GetExeDir()). FileOpen() looks in the data directory
# LAST, after the working directory and the -Yi paths, so a user's own
# astrolog.as -- "File / Save Program Settings" offers the working
# directory, which is $HOME for a menu launch -- wins over the shipped
# one, which only root can edit.
#
# The list of data is the Windows package's (tools/package-windows-qt.py),
# so an installed copy carries what a Windows user's does. Before
# 2026-10-25 this target wrote two-line wrappers that ran the in-tree
# binaries by absolute path, and the installed commands stopped working
# the day the checkout moved (QT_GUI_PLAN.md item 292).
#
#   make install                     # /usr/local, needs root
#   make install PREFIX=$$HOME/.local  # no root
#   make uninstall                   # same PREFIX
#
PREFIX ?= /usr/local
BINDIR = $(DESTDIR)$(PREFIX)/bin
DATADIR = $(DESTDIR)$(PREFIX)/share/astrolog
CMDS = $(NAME) astrolog-qt
DATA_FILES = astrolog.as atlas.as timezone.as sefstars.txt seorbel.txt \
  astexo.csv earth.bmp astrlog1.ico astrlog3.ico astrolog.htm changes.htm \
  astrolog.url astrlog2.url \
  license.htm cgif-license.txt swisseph-license.txt third-party-licenses.txt
DATA_DIRS = ephem font icons

# The Qt build also gets a menu entry and an icon, in the two places the
# freedesktop specs put them. Both are staged through DESTDIR, but Exec=
# and the icon name inside the .desktop file must be the FINAL paths, not
# the staged ones -- that is the whole distinction, and getting it wrong
# produces a launcher that works only on the machine that built it.
#
# The icons are the same artwork Windows uses: astrlog1.ico is the "icon"
# resource astrolog.rc lists first, and icons/astrolog{16,32,48}.png are
# its three frames extracted once, since .ico is not a format the icon
# theme spec expects. hicolor is the fallback theme every desktop reads.
APPDIR = $(DESTDIR)$(PREFIX)/share/applications
ICONDIR = $(DESTDIR)$(PREFIX)/share/icons/hicolor
ICONSIZES = 16 32 48

# share/astrolog is this program's alone, so a reinstall replaces it
# whole: a file a newer version renamed must not linger beside its
# replacement, read by nothing and taking space. The case guard is there
# because the directory is removed recursively, and it is never anything
# but .../share/astrolog by construction.
install: $(NAME) qt
	mkdir -p "$(BINDIR)"
	@for b in $(CMDS); do \
	  cp $$b "$(BINDIR)/$$b.new" && chmod 755 "$(BINDIR)/$$b.new" && \
	  mv -f "$(BINDIR)/$$b.new" "$(BINDIR)/$$b" && \
	  echo "installed $(BINDIR)/$$b"; \
	done
	@case "$(DATADIR)" in */share/astrolog) ;; \
	  *) echo "install: refusing to replace $(DATADIR)"; exit 1;; esac
	rm -rf "$(DATADIR)"
	mkdir -p "$(DATADIR)"
	cp $(DATA_FILES) "$(DATADIR)/"
	cp -R $(DATA_DIRS) "$(DATADIR)/"
	@echo "installed $(DATADIR): $(DATA_DIRS) and $(words $(DATA_FILES)) files"
	mkdir -p "$(APPDIR)"
	@{ echo '[Desktop Entry]'; \
	   echo 'Type=Application'; \
	   echo 'Version=1.0'; \
	   echo 'Name=Astrolog'; \
	   echo 'GenericName=Astrology Chart Calculator'; \
	   echo 'Comment=Cast and display astrological charts'; \
	   echo 'Exec=$(if $(word 2,$(PREFIX)),"$(PREFIX)/bin/astrolog-qt",$(PREFIX)/bin/astrolog-qt)'; \
	   echo 'Icon=astrolog'; \
	   echo 'Terminal=false'; \
	   echo 'Categories=Science;Astronomy;'; \
	   echo 'Keywords=astrology;horoscope;chart;ephemeris;zodiac;'; \
	   echo 'StartupNotify=true'; \
	 } > "$(APPDIR)/astrolog.desktop"
	@echo "installed $(APPDIR)/astrolog.desktop"
	@for s in $(ICONSIZES); do \
	  mkdir -p "$(ICONDIR)/$${s}x$${s}/apps" && \
	  cp icons/astrolog$$s.png "$(ICONDIR)/$${s}x$${s}/apps/astrolog.png" && \
	  echo "installed $(ICONDIR)/$${s}x$${s}/apps/astrolog.png"; \
	done

uninstall:
	@for b in $(CMDS); do \
	  $(RM) "$(BINDIR)/$$b" && echo "removed $(BINDIR)/$$b"; \
	done
	@case "$(DATADIR)" in */share/astrolog) ;; \
	  *) echo "uninstall: refusing to remove $(DATADIR)"; exit 1;; esac
	@rm -rf "$(DATADIR)" && echo "removed $(DATADIR)"
	@$(RM) "$(APPDIR)/astrolog.desktop" && \
	  echo "removed $(APPDIR)/astrolog.desktop"
	@for s in $(ICONSIZES); do \
	  $(RM) "$(ICONDIR)/$${s}x$${s}/apps/astrolog.png" && \
	  echo "removed $(ICONDIR)/$${s}x$${s}/apps/astrolog.png"; \
	done

.PHONY: default check check-full clean clean-console qt qt-test qt-asan qt-ubsan qt6 qt6-test win wcli all \
	install uninstall

# Compiler-generated header dependencies; see Makefile.qt for the
# reasoning and what the hand-written version missed.
-include $(OBJS:.o=.d)

# An object with no .d is out of date; see Makefile.qt.
$(OBJS:.o=.d):
$(OBJS): %.o: %.d
#
