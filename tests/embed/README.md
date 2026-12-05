# Embedding tests (Painted Wall `docs/plans/mac-wine-embed.md`, steps a and b)

Build: `clang -fobjc-arc -framework AppKit -framework QuartzCore -o host host.m` (likewise `glprod.m`
with `-framework OpenGL -framework IOSurface -Wno-deprecated-declarations`, and `avg.m` with
`-framework Foundation -framework ImageIO -framework CoreGraphics`), into a scratch directory next to
`check.sh`.

- `glprod <window|A|B|B2> [seconds]`: OpenGL drawn the way winemac draws it (an NSOpenGLContext on a
  view), with the chosen way of giving it a CAContext.
- `host <contextId> [seconds]`: shows a context through a CALayerHost and prints its window number.
  `HOST_FIT=WxH` scales a WxH window to fit, letterboxed, as Painted Wall will.
- `winid <pid>` (`-framework Foundation -framework CoreGraphics`): one process's on-screen windows
  with their level and alpha, to capture a test's own game window with `screencapture -l` and
  nothing else. `client.py` prints it for every process that said hello.
- `check.sh <producer...>`: hosts the first context the producer prints (`CTX_NTH=n` for the nth) and
  prints the host window's average colour in three captures of that window only. A test colour that
  changes means the hosted picture is live.
- Wine side: `WINEMAC_EMBED_TEST=A|B|BM` and `WINEMAC_EMBED_STATS=1` in winemac.drv
  (Wine commit `0fb5b155`), e.g. `WINEMAC_EMBED_TEST=A check.sh <runner>/bin/wine tests/build/d3d11_device64.exe 12`.
- `client.py` (run with `python3 -I`): Painted Wall's side of the socket for step b. Starts the command
  with `PAINTEDWALL_EMBED_SOCKET` set, answers `hello` with a screen, hosts the first window, checks the
  hosted picture and with `--inputs` sends focus, keys, clicks, the wheel and a screen change, e.g.
  `client.py --tools DIR --seconds 60 --inputs --inputs-at 25 -- fumarole launch 1794680 --wine
  <runner>/bin/wine -- -force-d3d11`. `EMBED_KEEP=1` keeps the captures.
