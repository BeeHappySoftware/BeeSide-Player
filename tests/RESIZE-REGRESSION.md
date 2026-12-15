# Native resize regression (0.9.13)

On Haiku, test each of the three cabinet styles in native and Classic window modes.
- Drag the native bottom-right corner wide, tall, then diagonally; the final cabinet should retain the 812:470 design ratio (allowing pixel rounding).
- Resize using the native edges and the cabinet grip, including minimum and maximum sizes. Check the controls, grille, display and Hertz remain aligned.
- Release the mouse and check the cabinet redraws sharply. Switch window styles and resize again.
- Quit and restart; check the saved size remains proportional. Repeat with a previously stretched saved frame.
- Confirm rapid radio station changes still work.

Host-side syntax and resize arithmetic checks cannot verify the native decorator's event behaviour.
