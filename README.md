# Veltrix Chess

A desktop chess app powered by **Stockfish 19**, with a clean board, adjustable skill and thinking time, move history, undo, board flipping, promotion choice, and PGN import/export. Play as either color. The standalone UCI engine is also included in the Windows build for use with other chess GUIs.

This is a new implementation. The `veltrix-ultimate` branch contains an incomplete custom C++ engine (several required files are missing), so this app uses Stockfish rather than presenting that code as a working or trained engine. Stockfish is a strong, independently developed engine; no new training or Elo improvement is claimed here.

## Windows download

Open **Actions → Test and build Windows app**, select a successful run, and download the **Veltrix-Chess-Windows-x64** artifact. Unzip it and run `Veltrix-Chess.exe`. It contains the engine; no Python installation is needed. `Stockfish-UCI.exe` is a separate command-line UCI engine for other interfaces. The build targets 64-bit Windows; Windows may show a SmartScreen warning for an unsigned executable.

## Playing

Click a piece and then a highlighted destination. Select **Play Black** to start a new game as Black; **Flip board** only changes the view. Undo takes back a full turn when possible. The strength slider controls Stockfish's Skill Level (0–20), and think time sets the maximum approximate time per move. Open PGN loads the first game's main line, and Save PGN exports the current game. Draws claimable by either side are treated as game over. To start a fresh game, select New game. Changing side also starts a fresh game.

## Run from source

Install Python 3.10+ with Tk support and `pip install -r requirements.txt`. Install a UCI-compatible Stockfish binary and set `VELTRIX_ENGINE` to its full path (on Windows, e.g. `set VELTRIX_ENGINE=C:\\path\\stockfish.exe`); then run `python run.py`. Alternatively put the binary at `engine/stockfish.exe` on Windows or `engine/stockfish` on Linux/macOS. Run tests with `python -m unittest discover -s tests -v`.

The Windows GitHub Actions workflow downloads the official Stockfish 19 universal x86-64 release and packages it with PyInstaller. The universal build is for typical x86-64 PCs, not native Windows ARM. See [THIRD_PARTY.md](THIRD_PARTY.md) for licensing and source links.
