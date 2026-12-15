# Native radio switching regression checks (not yet run)

Build on Haiku and start from Terminal with `./Bee_Side_Player`.

1. Select a station, then immediately select another while CONNECTING is displayed. The window must remain interactive and only the last station should play.
2. Select A, B, C rapidly; repeat with a slow or unreachable station first. Check that the latest selection plays, or a connection error appears if it is unavailable.
3. Switch between playing stations, favourites and custom streams; resize and open settings while connecting.
4. Pause while connecting; the resulting stream must remain paused until Play is pressed. Test opening local music and quitting while a connection is pending (these paths still join the worker).
5. Verify all cabinet styles, Hertz modes, saved stations, playlists, podcast downloads and settings from the previous build. Check More settings at normal and minimum window sizes.

Record Terminal output and the station URLs if a freeze or wrong station occurs.
