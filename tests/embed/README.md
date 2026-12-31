# Embedding tests (openSU `docs/plans/mac-wine-embed.md`)

The step-a experiments (hosting a context through CALayerHost, checked by screen capture) are done
and recorded in the top README; their tools were removed on 2026-12-09.

- `client.py`: openSU's side of the socket, with no window and no screen capture (the picture is
  checked through `tests/desktop_run.py`'s frame probe). Starts the command with
  `OPENSU_EMBED_SOCKET` set, answers `hello` with a screen, and sends one script to the first window:
  `--inputs` (focus, keys, clicks, the wheel and a screen change) or `--cursor` (each move as both
  `mouse` and `relative`, as openSU sends it, with `embed_input.c` hiding, clipping, warping and
  showing its cursor between clicks; each click is printed beside the expected place), e.g.
  `WINEPREFIX=scratch/embed/prefix uv run --frozen python tests/embed/client.py --cursor --seconds 60
  -- <runner>/bin/wine embed_input64.exe 50`.
  `--menu` with `embed_input64.exe 25 full` checks that a full-screen window alone does not confine the pointer (openSU 680).
- `session_screen.py`: starts the prefix's session without the socket, as openSU does ahead of a game, then checks through
  `client.py` that `screen_size.c` gets openSU's screen (issue 18).
