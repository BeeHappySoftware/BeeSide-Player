.DEFAULT_GOAL := all

APP = Bee_Side_Player
SRC = src/main.cpp src/RadioWindow.cpp src/RadioView.cpp src/StreamWindow.cpp \
	src/SettingsWindow.cpp src/RadioBrowser.cpp src/Player.cpp \
	src/StreamSource.cpp src/AdapterIO.cpp src/Settings.cpp src/PodcastLibrary.cpp src/PodcastIndex.cpp src/PodcastWindow.cpp Canvas.cpp
OBJ = $(SRC:.cpp=.o)

CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra
# The application icon. rc compiles the resource script, xres attaches it to
# the executable Tracker and the Deskbar read their icon from.
RESOURCE = BeeSidePlayer.rsrc
RC ?= rc
XRES ?= xres
MIMESET ?= mimeset

# BMediaIO (and the flags we report to the Media Kit) live in
# private/media/experimental; the net services classes are in
# private/netservices. These are the same private paths StreamRadio needs.
PRIVATE_HEADERS = /boot/system/develop/headers/private/media \
	/boot/system/develop/headers/private/media/experimental \
	/boot/system/develop/headers/private/netservices \
	/boot/system/develop/headers/private/interface \
	/boot/system/develop/headers/private/shared
# -isystem rather than -I: these are Haiku's private headers, and their own
# inline stubs warn (SetTimeout ignores its argument). Ours should not be
# silenced, so the suppression is scoped to the system headers.
CXXFLAGS += $(addprefix -isystem ,$(PRIVATE_HEADERS))

# shared carries the BPrivate helpers libnetservices needs (HashString, MD5)
# as well as the RWLocker the vendored BAdapterIO locks with.
LIBS = -lbe -lmedia -lroot -ltracker -lbnetapi -lnetservices -lshared -lcurl -lexpat -ltranslation

# Packaging: `make Package` turns the built radio into an installable .hpkg.
VERSION = 0.9.13
# uname -m reports "BePC" for 32-bit x86, which packages call x86.
ARCH ?= $(shell uname -m | sed -e 's/^BePC$$/x86/')
PKG = Bee_Side_Player-$(VERSION)-1-$(ARCH).hpkg
PKG_TREE = packaging/tree
PACKAGE_TOOL ?= package
COPYATTR ?= copyattr

$(RESOURCE): BeeSidePlayer.rdef BeeSidePlayer.hvif
	$(RC) -o $@ BeeSidePlayer.rdef

$(APP): $(OBJ) $(RESOURCE)
	$(CXX) $(LDFLAGS) -o $@ $(OBJ) $(LIBS)
	$(XRES) -o $@ $(RESOURCE)
	# So Tracker reads the icon and the file type from the executable.
	$(MIMESET) -f $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -I. -c $< -o $@

src/Player.o: src/Player.cpp src/Player.h src/StreamSource.h
src/StreamSource.o: src/StreamSource.cpp src/StreamSource.h src/AdapterIO.h
src/AdapterIO.o: src/AdapterIO.cpp src/AdapterIO.h
src/RadioView.o: src/RadioView.cpp src/RadioView.h \
	src/RadioWindow.h src/Player.h src/RadioBrowser.h src/Settings.h Canvas.h \
	Theme.h src/SettingsWindow.h src/HertzSprites.h src/HertzDance.h src/HertzRest.h
src/RadioBrowser.o: src/RadioBrowser.cpp src/RadioBrowser.h
src/PodcastLibrary.o: src/PodcastLibrary.h
src/PodcastIndex.o: src/PodcastIndex.h src/PodcastLibrary.h
src/PodcastWindow.o: src/PodcastIndex.h src/PodcastWindow.h src/PodcastLibrary.h src/RadioWindow.h
src/RadioWindow.o: src/RadioWindow.cpp src/RadioWindow.h src/RadioView.h \
	src/StreamWindow.h src/PodcastWindow.h src/Settings.h Theme.h
src/SettingsWindow.o: src/SettingsWindow.cpp src/SettingsWindow.h Theme.h
src/StreamWindow.o: src/StreamWindow.cpp src/StreamWindow.h src/RadioWindow.h
src/main.o: src/main.cpp src/RadioWindow.h src/AppSignature.h
src/Settings.o: src/Settings.cpp src/Settings.h
Canvas.o: Canvas.cpp Canvas.h Theme.h

# An .hpkg is an archive whose top directory becomes /boot/system, with a
# .PackageInfo beside it. BFS has no hard links, and cp does not carry
# attributes, so the copy is followed by copyattr: the icon and the application
# signature have to reach the package as rc and xres wrote them, because
# Tracker and the roster read them from there.
Package: $(APP)
	rm -rf $(PKG_TREE)
	mkdir -p $(PKG_TREE)/apps
	cp $(APP) $(PKG_TREE)/apps/$(APP)
	$(COPYATTR) $(APP) $(PKG_TREE)/apps/$(APP)
	# `package create` accepts a licence name only when it finds the text under
	# /system/data/licenses or, failing that, inside the package itself at
	# data/licenses/<name> — which for this tree is /boot/system/data/licenses.
	mkdir -p $(PKG_TREE)/data/licenses
	cp packaging/licenses/* $(PKG_TREE)/data/licenses/
	mkdir -p $(PKG_TREE)/documentation/Bee_Side_Player
	cp LICENSE.txt THIRD_PARTY_NOTICES.txt ARTWORK_LICENSE.txt CREDITS.txt PRIVACY.txt USER-GUIDE.md docs/Bee_Side_Player_User_Manual.pdf branding/BeeHappySoftware.jpeg $(PKG_TREE)/documentation/Bee_Side_Player/
	# The Deskbar fills its Applications menu from data/deskbar/menu, and an
	# installed package may only add to it through such a link. Four levels up
	# from Applications is /boot/system, where apps/$(APP) lives.
	mkdir -p $(PKG_TREE)/data/deskbar/menu/Applications
	ln -s ../../../../apps/$(APP) \
		$(PKG_TREE)/data/deskbar/menu/Applications/$(APP)
	sed -e 's/@VERSION@/$(VERSION)/' -e 's/@ARCH@/$(ARCH)/' \
		packaging/.PackageInfo > $(PKG_TREE)/.PackageInfo
	rm -f $(PKG)
	$(PACKAGE_TOOL) create -C $(PKG_TREE) $(PKG)
	# So the package file itself shows the radio's icon in Tracker.
	$(COPYATTR) -n BEOS:ICON $(APP) $(PKG)
	@echo "built $(PKG) — install with: pkgman install ./$(PKG)"

package: Package

clean:
	rm -f $(OBJ) $(APP) $(RESOURCE) $(PKG)
	rm -rf $(PKG_TREE)

.PHONY: clean Package package

all: $(APP)
.PHONY: all
