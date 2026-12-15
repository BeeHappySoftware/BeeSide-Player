# Bee Side Player 0.9.13 — Proportional cabinet resizing

New name and supplied HVIF icon. Based on Bee reTuned 0.9.11; its radio cancellation logic is retained. Existing package identity, MIME signature and Audioaddict settings directory are retained for upgrades. Quit the old build before launching this one. Native testing and public release clearance are outstanding.

## Previous release: BEataddict 0.9.10 — The Retro Collection

Release preparation baseline 0.9.13. Licensed under the Bee Happy Software Free Use Licence v1.0; see LICENSE.txt and THIRD_PARTY_NOTICES.txt. Public release remains subject to artwork/name clearance and native package validation. See the [illustrated user manual](docs/Bee_Side_Player_User_Manual.pdf).

## Historical release: BEataddict 0.9.8 — Rebranding Preview

Formerly Audioaddict. This preview changes the application name, executable, signature and package identity, but retains the existing Audioaddict settings directory intentionally. Quit the old application before using this build; do not run both versions simultaneously. Back up `~/config/settings/Audioaddict` before upgrading. No files are moved or copied. Native window mode remains the default for new users. The previous icon and licensing status are retained. Public distribution is pending rights and name clearance.

The following sections include historical release notes; later entries supersede earlier limitations.

Settings > Window style switches between the default native titled window and the optional borderless cabinet without rebuilding the player. Existing saved window choices are respected; fresh installations start in Native mode. The selection is persisted separately from the advanced settings window. Native close requests normal application shutdown. Native window controls and live switching require Haiku testing.

Hertz offers Occasional (default), Companion and Hidden modes in integrated Settings. Companion settles on the final sleeping frame and persists until dismissed by double-click or a mode change. Hidden allows H + J only. All appearances are bottom-anchored. H + J and the scheduled :30 appearance alternate between the original dancing animation and the genuine sleeping GIF (30 frames at 100 ms each) along the bottom of the speaker grille. Sleeping animation plays once and holds its final frame until the six-second appearance ends. The optional developer tool tools/make-hertz-rest.py regenerates embedded sprites (Pillow, numpy and scipy are needed only for regeneration). Native UI testing and artwork rights confirmation remain outstanding.

Native C++17 retro audio player derived from Aurelia. Retains music, internet radio, station browsing and themes. Adds scrollable navigation behind the grille, retaining the native Podcasts window.

## Build on Haiku

Install the Haiku development tools and curl/Expat development packages (typically `pkgman install curl_devel expat_devel`; package names may vary on other systems). The original private Media Kit and network headers remain required. Then run `make`, or `make Package` to create an HPKG. Install the resulting package using `pkgman install ./Bee_Side_Player-0.9.13-1-$(uname -m).hpkg` (adjust architecture if needed).

## What's new in 0.9.7

- Settings cycles cabinet styles independently of palette, window style and Hertz mode.
- Radio search rejects incomplete, oversized and malformed HTTP responses, checks cancellation during reads and reports search outcomes to stderr. The intermittent crash reported in 0.8.0 has not been reproduced or conclusively fixed.
- Window position and cabinet preferences replace existing values rather than appending duplicate settings fields.
- Native compilation and UI testing are outstanding. The existing icon is retained; persistent diagnostic logs, last-source restoration, broad keyboard navigation and optimisation are deferred. No new dependencies.

## What's new in 0.8.0

- Music > Open Files / Folders accepts folders and recursively scans common audio extensions. Scanning runs on the UI thread, skips hidden entries and symlinks, and is bounded to 10,000 tracks per scan and 24 levels. Import replaces the current playlist.
- Right-click the cabinet for Save music playlist and Load music playlist. One M3U8 playlist is stored in the Audioaddict settings directory; loading replaces the current list and begins playback. Missing files are skipped.
- Right-click for Music shuffle and Music repeat (OFF / ALL / ONE). Preferences persist; repeat controls automatic track completion, and shuffle affects Next rather than Previous.
- Manually entered HTTP(S) streams can be saved from the Radio page using Save Station. Their initial name is the URL.
- Recently tuned directory/favourite stations appear in the cabinet context menu (up to eight, session-only).
- Podcast tools and cabinet geometry are retained. Artist/album/genre indexing, artwork, equaliser and full playlist management remain deferred. Native Haiku compilation and UI testing are still required.

## What's new in 0.7.0

- Right-click the cabinet for a 15/30/45/60-minute sleep timer or cancellation. Expiry pauses playback and saves podcast progress. The LCD shows remaining minutes; the timer is session-only.
- Double-click additional unsaved episodes in the current episode list during an active download to queue up to 50. The queue is sequential and session-only; Cancel clears the queue and stops the active transfer. A failed episode does not block subsequent queued episodes.
- Podcasts > Refresh all feeds refreshes the cached subscribed RSS feeds sequentially. Reopen the episode list afterwards. This is manual batch refresh, not scheduled refresh.
- Right-click > Export OPML saves `subscriptions.opml` in the user settings `Audioaddict/podcasts` folder. To import, put an OPML file with that name in the same folder and select Import OPML. Imports merge unique HTTP(S) feeds and refresh them. Export replaces the previous OPML file. Existing subscriptions are retained.
- Right-click > Podcast storage reports the number and total MiB of saved audio files (not partial files). Delete episodes through the existing details page.
- A cancelled or failed episode can retain a verified partial file for the next download attempt, even after a normal restart. Use the same interface for both attempts. Resume requires a strong matching ETag and a valid byte range; otherwise the transfer starts over. Abrupt process termination may lose resume metadata. No partial file is exposed as playable.

The playback engine is unchanged. Pitch-preserving speed, scheduled refresh, new-episode flags, integrated artwork, automatic deletion and richer storage controls remain future work. Avoid simultaneous feed editing in the advanced manager and cabinet. Native Haiku testing is required.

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

## Roadmap

- 0.4: podcast discovery and artwork.
- 0.5: listening position and download management.
- 0.6: streaming and advanced playback controls.

Original third-party copyright and licence notices retained. Bee Happy Software contributions are covered by LICENSE.txt; third-party rights remain separate.

## Podcast Index discovery (0.4.0)
Open Podcasts from the audio centre. Enter a programme name in Search, select a result, and click Subscribe selected result. The existing RSS subscription and offline download workflow remains available. The public Apple-compatible Podcast Index endpoint (`https://api.podcastindex.org/search?term=...`) is documented as not requiring API credentials. Search terms are sent to Podcast Index only when a search is requested. Search is performed in the background; Cancel stops an active transfer. No new libraries are needed. Artwork, trending categories and in-grille episode navigation are deferred.

The local JSON fixtures and RSS tests pass, and the 14 source files pass stub-based syntax checks. The live directory request could not be verified because DNS resolution failed in the build environment. Native compilation and runtime testing remain outstanding.

### 0.4.1 diagnostic update
Run `./Bee_Side_Player` from Terminal; diagnostics are always enabled in this build.
Delete and re-download a failing episode, then select Play. Capture the
`[download]`, `[podcast]` and `[player]` lines. The audio header check is a
heuristic, not a full integrity or decoder test; uncommon containers may be
rejected. File extensions still follow RSS metadata for cache compatibility.
Playback status confirms decoder opening, not audible output. Native testing
is required. No changes to the settings directory or cabinet design.

## 0.4.2 interface update

Downloaded episodes now use a sage-green row and [Saved] label, with native selection highlighting taking precedence. The podcast manager can be resized; the episode list expands with the window. LCD source labels distinguish podcasts from radio and music. Download progress remains in the status line. Artwork, listening history and persistent resume are deferred. Native visual verification is required.

## 0.4.3 artwork and episode information

The podcast window has a new cover and scrollable episode information panel. Selecting a subscription fetches RSS channel artwork in the background (iTunes image or RSS image URL, maximum 4 MiB per transfer) and caches it in the podcast settings directory. Missing or unsupported covers show a placeholder. Select an episode for its description, publication date and duration if present in the feed. Descriptions are displayed as plain text with basic tag stripping, not rendered HTML. The Haiku Translation Kit (`-ltranslation`) provides image decoding. Existing audio playback, subscriptions, saved files and green download indicators are retained. No native build or live artwork test has been performed here; the portable metadata tests and stub syntax checks do not replace native testing. Artwork is subscription-level, not episode-specific.

## 0.4.5 window polish

Podcast manager uses a sage panel, consistent spacing and aligned controls. It hides after the player reports successful playback; reopen Podcasts to return to your selection. Failed playback leaves the manager visible. Native controls and the audio engine are retained.

## 0.4.5 integrated podcast panel
Hover over the grille and choose Podcasts. My subscriptions opens cached feeds; Downloaded episodes lists saved files in currently subscribed cached feeds. Select a row and choose Download or Play. Saved files use green rows and a Saved label. The Download button becomes Cancel Download during a transfer. The panel closes on successful playback. Search Podcasts and Manage / RSS open the existing advanced manager, which also supports feed refresh, deletion, artwork and descriptions. Return to Podcast home and reopen a list to reload cached subscriptions after changes in the manager. Resume history and integrated discovery are not implemented yet. Existing audio engine unchanged. Native testing required.

## 0.4.6 integrated discovery
Open Podcasts behind the grille, click Search Podcasts, enter a term in the small native dialog, select a result in the cabinet and click Subscribe. Add RSS Feed uses the same dialog and fetches the feed in the background. The left action cancels an active transfer. The advanced manager remains available for artwork, details, refreshing and deleting downloads. Avoid simultaneous subscription edits in the advanced manager and cabinet; reopen the manager to refresh its subscription list. Native UI and live search require testing.

## 0.4.7 integrated episode details and management
Select an episode and press DETAILS for scrollable title, date, duration and description. DOWNLOAD and PLAY remain available from details. DELETE requires a second press; deletion is blocked while a podcast is loaded. On a subscription's episode list, deselect the episode by clicking it again to reveal MANAGE FEED, then REFRESH or UNSUBSCRIBE (press twice to confirm). Unsubscribing retains downloaded files. Artwork stays in the advanced manager for now. Avoid simultaneous edits in both interfaces. Native UI testing remains required.

## 0.5.0 — Continue Listening

Progress is stored atomically in `podcasts/listening-history` under the existing Audioaddict settings directory, keyed by enclosure URL. Progress is saved every five seconds, on pause, source change and normal quit. Playing a partially heard episode seeks to the saved position. Press Previous while a podcast is loaded to restart it; Next is inactive for podcasts in this release. End of episode pauses instead of looping. Completion is inferred from end-of-decoding and proximity to the reported duration; duration estimates can be imperfect.

The integrated Podcasts menu includes Continue Listening (saved partial episodes) and Listening History (previously opened episodes). Lists use cached subscribed feed metadata, so removed/expired feed entries may not appear even though progress remains stored. Partial entries show percent and a green progress rail; completed entries are muted and labelled Played. Artwork remains in the advanced manager. No new dependencies. Native Haiku testing is required.

Suggested test: play a downloaded episode, seek to a known position, pause, quit normally, reopen, choose Continue Listening, and verify playback resumes near the saved position. Repeat with a second episode and switch to radio to verify independent progress. Test Previous to restart and playback near the end to verify Played status.

## 0.5.1 — Download reliability

Episode transfers use a 30-second connection timeout, 120-second low-speed timeout and no overall time limit. Up to three retries follow transient failures. Resume within the active transfer requires a strong ETag and matching Content-Range; otherwise restart safely. Partial files are removed after final failure or cancellation. Terminal logs include attempts, offsets, elapsed time, average speed and curl error detail. Feed and artwork timeouts remain unchanged.

## 0.5.2 — Radio favourites

Tune a station from RADIO, then press SAVE STATION. Saved rows are green and labelled [Saved]. Scroll the main navigation to FAVOURITES to access the stored list without a directory search. Tune a saved station and press REMOVE FAVOURITE to remove it; playback is not interrupted. Previous/Next walk the source list from which the station was tuned. Saved stations are keyed by stream URL and stored atomically in `Audioaddict/radio-favourites`. Custom stream URLs are not currently saveable. No podcast download or playback logic changes in this release (only the version in the HTTP user agent). Native UI and persistence testing remains required.

## 0.6.0 — Podcast skip controls

When a downloaded podcast is loaded, the physical Previous and Next buttons display -15 and +30 and seek backward 15 seconds or forward 30 seconds. P/N keyboard shortcuts use the same controls. Skips clamp to the episode timeline and preserve play/pause state except when skipping to the end, which pauses and marks the episode complete. With unknown duration, forward skip is disabled. To restart, seek to the beginning using the LCD progress slider. Music and radio retain their original navigation and icons. Playback speed is unchanged and deferred to a separate release. Existing history, favourites, downloads and cabinet geometry are retained. Native Haiku seeking accuracy and end-of-episode behaviour require testing.

## 0.6.1 — Double-click shortcuts

In the cabinet, double-click an unsaved podcast episode to download it, or a saved episode to play/resume it. A transfer already in progress is not cancelled by double-click. Radio and favourites retain single-click tuning; double-click does not reconnect to the same station. The advanced manager is unchanged.

## 0.6.2 — Navigation readability
Back and section headings increase from 12 to 18 design pixels (before scaling). Podcast status text shares the larger font and is fitted to the available width. The Back hit area is wider. Playback, lists and action buttons are unchanged.

## Retro Collection
Original Classic, Walnut Heritage (woven grille and procedural wood), Vintage Traveller (circular speaker, chrome trim and decorative handle). The controls and rectangular hidden navigation panel share the original geometry. Palette selection continues to affect the controls and LCD; new cabinet materials have fixed finishes. Native window remains the default for new installations.
