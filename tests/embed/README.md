# Embedding experiments (openSU `docs/plans/mac-wine-embed.md`, step a)

Build: `clang -fobjc-arc -framework AppKit -framework QuartzCore -o host host.m` (likewise `glprod.m`
with `-framework OpenGL -framework IOSurface -Wno-deprecated-declarations`, and `avg.m` with
`-framework Foundation -framework ImageIO -framework CoreGraphics`), into a scratch directory next to
`check.sh`.

- `glprod <window|A|B|B2> [seconds]`: OpenGL drawn the way winemac draws it (an NSOpenGLContext on a
  view), with the chosen way of giving it a CAContext.
- `host <contextId> [seconds]`: shows a context through a CALayerHost and prints its window number.
- `check.sh <producer...>`: hosts the first context the producer prints (`CTX_NTH=n` for the nth) and
  prints the host window's average colour in three captures of that window only. A test colour that
  changes means the hosted picture is live.
- Wine side: `WINEMAC_EMBED_TEST=A|B|BM` and `WINEMAC_EMBED_STATS=1` in winemac.drv
  (`patches/macos/0005`), e.g. `WINEMAC_EMBED_TEST=A check.sh <runner>/bin/wine tests/build/d3d11_device64.exe 12`.
