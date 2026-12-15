# Bee Side Player 0.9.13 — Proportional cabinet resizing

<p align="center">
  <img src="branding/BeeHappySoftware.png" alt="Bee Happy Software" width="190">
</p>

<p align="center"><strong>Music · Radio · Podcasts</strong><br><em>Inspired by the past. Tuned for the future.</em></p>

## The Retro Collection

| Original Classic | Walnut Heritage | Vintage Traveller |
| --- | --- | --- |
| ![Original Classic cabinet preview](artwork/preview-classic.png) | ![Walnut Heritage cabinet preview](artwork/preview-walnut.png) | ![Vintage Traveller cabinet preview](artwork/preview-traveller.png) |

*Cabinet renderer previews, rather than live application screenshots.*



New name and supplied HVIF icon. Based on Bee reTuned 0.9.11; its radio cancellation logic is retained. Existing package identity, MIME signature and Audioaddict settings directory are retained for upgrades. Quit the old build before launching this one. Native testing and public release clearance are outstanding.

See the [illustrated user manual](docs/Bee_Side_Player_User_Manual.pdf).



Settings > Window style switches between the default native titled window and the optional borderless cabinet without rebuilding the player. Existing saved window choices are respected; fresh installations start in Native mode. The selection is persisted separately from the advanced settings window. Native close requests normal application shutdown. Native window controls and live switching require Haiku testing.

Hertz offers Occasional (default), Companion and Hidden modes in integrated Settings. Companion settles on the final sleeping frame and persists until dismissed by double-click or a mode change. Hidden allows H + J only. All appearances are bottom-anchored. H + J and the scheduled :30 appearance alternate between the original dancing animation and the genuine sleeping GIF (30 frames at 100 ms each) along the bottom of the speaker grille. Sleeping animation plays once and holds its final frame until the six-second appearance ends. The optional developer tool tools/make-hertz-rest.py regenerates embedded sprites (Pillow, numpy and scipy are needed only for regeneration). Native UI testing and artwork rights confirmation remain outstanding.

Native C++17 retro audio player derived from Aurelia. Retains music, internet radio, station browsing and themes. Adds scrollable navigation behind the grille, retaining the native Podcasts window.

## Build on Haiku

Install the Haiku development tools and curl/Expat development packages (typically `pkgman install curl_devel expat_devel`; package names may vary on other systems). The original private Media Kit and network headers remain required. Then run `make`, or `make Package` to create an HPKG. Install the resulting package using `pkgman install ./Bee_Side_Player-0.9.13-1-$(uname -m).hpkg` (adjust architecture if needed).


## Cabinet changes

The duplicate tabs have been removed from the music and radio pages. A Back button and section heading remain. The now-playing title uses larger text and up to two lines, and list titles are enlarged. Play/Pause and Power occupy separate matching keys; Power requests a normal application shutdown.

The common bottom action bar is removed. Music has Open Files at the top of its list; Radio has Search Stations and Add Stream URL. Power remains the cabinet quit control. The list band now fits seven rows at normal scale, and navigation bars are taller. The external grille dimensions are unchanged to preserve cabinet alignment.

## Audio centre

Hover over the speaker grille to reveal three full-width navigation bars. Choose RADIO for the station directory or MP3 / MUSIC for the local playlist. BACK returns to the navigation panel. Scroll down with the mouse wheel or click MORE to reveal SETTINGS and ABOUT; use UP to return. PODCASTS opens the integrated podcast interface, SETTINGS opens integrated settings, and ABOUT opens the about page of the settings window. Move the pointer away to restore the grille. Playback continues while navigating. The scrollbar indicates position; use the wheel or UP/MORE controls to move it. Scroll to FAVOURITES to see saved radio stations.

## Podcasts

1. Hover over the speaker grille and click PODCASTS (or right-click and choose Podcasts…).
2. Paste a direct HTTP(S) RSS 2.0 feed URL and select Subscribe.
3. Select a subscription, then an episode. Select Download and wait until complete. Downloaded entries have an asterisk.
4. Select the downloaded episode and Play offline. The main player takes over playback (replacing the current queue). Use its existing pause, seek and volume controls.
5. Refresh updates the selected feed; Cancel stops a transfer; Delete file removes an episode download. Unsubscribe retains downloaded files. Cached feeds and subscriptions survive restarts.

Files live in the user settings directory under `Audioaddict/podcasts`. Downloads are capped at 1 GiB per episode and feeds at 8 MiB. Only one transfer runs at a time. HTTPS uses curl's default certificate validation. Downloads are written to a temporary file and renamed on completion. No direct streaming, directory search, automatic refresh, resume-position tracking or bulk download management yet. Unsubscribed or older episodes no longer listed by a feed may need manual file management. The player may display the hashed filename instead of the episode title. Only RSS 2.0 audio enclosures with absolute HTTP(S) URLs are supported; codec support depends on the native Media Kit.

## Verification

`sh tools/syntax-check.sh` checks all 14 C++ source files using handwritten Haiku API stubs. `sh tools/podcast-test.sh` compiles and runs the portable RSS parser tests against real curl and Expat libraries. The 0.2.0 HTTP integration test was blocked in the build environment. A user reported 0.2.0 working on their system, but the 0.4.2 interface has not been compiled or runtime-tested on Haiku, RenkuOS or AIR/OS here. This is a source development preview, not a tested HPKG.


## Podcast Index discovery 
Open Podcasts from the audio centre. Enter a programme name in Search, select a result, and click Subscribe selected result. The existing RSS subscription and offline download workflow remains available. The public Apple-compatible Podcast Index endpoint (`https://api.podcastindex.org/search?term=...`) is documented as not requiring API credentials. Search terms are sent to Podcast Index only when a search is requested. Search is performed in the background; Cancel stops an active transfer. No new libraries are needed. Artwork, trending categories and in-grille episode navigation are deferred.

The local JSON fixtures and RSS tests pass, and the 14 source files pass stub-based syntax checks. The live directory request could not be verified because DNS resolution failed in the build environment. Native compilation and runtime testing remain outstanding.
