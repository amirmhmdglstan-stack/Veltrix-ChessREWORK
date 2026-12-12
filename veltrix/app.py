"""Veltrix Chess: a local desktop interface for a UCI engine."""
import os
import queue
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk
from pathlib import Path

import chess
import chess.engine
from veltrix.game import Game

BG = '#101821'
PANEL = '#182532'
TEXT = '#e8f0ef'
MUTED = '#9baeb7'
ACCENT = '#73d5ad'
LIGHT = '#d7e1cc'
DARK = '#718b7a'
PIECES = {'K':'♔','Q':'♕','R':'♖','B':'♗','N':'♘','P':'♙', 'k':'♚','q':'♛','r':'♜','b':'♝','n':'♞','p':'♟'}


def engine_path():
    """Environment override supports local development and alternative UCI engines."""
    override = os.environ.get('VELTRIX_ENGINE')
    if override:
        return override
    base = Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parent.parent))
    names = ('stockfish.exe', 'stockfish') if sys.platform == 'win32' else ('stockfish', 'stockfish.exe')
    for name in names:
        p = base / 'engine' / name
        if p.is_file():
            return str(p)
    return None


class App:
    def __init__(self, root):
        self.root = root
        self.root.title('Veltrix Chess')
        self.root.geometry('1100x760')
        self.root.minsize(830, 620)
        self.root.configure(bg=BG)
        self.game = Game()
        self.human = chess.WHITE
        self.flipped = False
        self.selected = None
        self.generation = 0
        self.thinking = False
        self.events = queue.Queue()
        self.engine = None
        self.path = engine_path()
        self.skill = tk.IntVar(value=12)
        self.seconds = tk.DoubleVar(value=1.0)
        self.status = tk.StringVar(value='Your move · play as White')
        self._build()
        self.redraw()
        self.root.after(100, self.poll)
        self.root.protocol('WM_DELETE_WINDOW', self.close)
        if not self.path:
            self.status.set('Engine not found · set VELTRIX_ENGINE or install a bundled build')

    def _button(self, parent, text, command):
        return tk.Button(parent, text=text, command=command, bg='#263c49', fg=TEXT, activebackground='#345465', activeforeground='white', relief='flat', padx=12, pady=9, font=('Segoe UI', 10, 'bold'), cursor='hand2')

    def _build(self):
        header = tk.Frame(self.root, bg=BG, padx=28, pady=16)
        header.pack(fill='x')
        tk.Label(header, text='♞  VELTRIX', fg=ACCENT, bg=BG, font=('Segoe UI', 18, 'bold')).pack(side='left')
        tk.Label(header, text='CHESS STUDIO', fg=MUTED, bg=BG, font=('Segoe UI', 10, 'bold')).pack(side='left', padx=14)
        tk.Label(header, text='POWERED BY STOCKFISH', fg=MUTED, bg=BG, font=('Segoe UI', 9)).pack(side='right')
        body = tk.Frame(self.root, bg=BG, padx=24, pady=8)
        body.pack(fill='both', expand=True)
        left = tk.Frame(body, bg=BG)
        left.pack(side='left', fill='both', expand=True)
        self.canvas = tk.Canvas(left, bg=BG, highlightthickness=0)
        self.canvas.pack(fill='both', expand=True)
        self.canvas.bind('<Configure>', lambda e: self.redraw())
        self.canvas.bind('<Button-1>', self.click)
        tk.Label(left, textvariable=self.status, bg=BG, fg=ACCENT, font=('Segoe UI', 11, 'bold'), anchor='w', pady=12).pack(fill='x')
        side = tk.Frame(body, bg=PANEL, padx=20, pady=20, width=290)
        side.pack(side='right', fill='y', padx=(20, 0))
        side.pack_propagate(False)
        tk.Label(side, text='YOUR GAME', bg=PANEL, fg=TEXT, font=('Segoe UI', 15, 'bold')).pack(anchor='w')
        tk.Label(side, text='Play, explore, improve.', bg=PANEL, fg=MUTED, font=('Segoe UI', 10)).pack(anchor='w', pady=(3, 18))
        row = tk.Frame(side, bg=PANEL); row.pack(fill='x')
        self._button(row, 'New game', self.new_game).pack(side='left', fill='x', expand=True, padx=(0, 4))
        self._button(row, 'Undo', self.undo).pack(side='left', fill='x', expand=True, padx=(4, 0))
        row = tk.Frame(side, bg=PANEL); row.pack(fill='x', pady=8)
        self._button(row, 'Play Black', self.switch_side).pack(side='left', fill='x', expand=True, padx=(0, 4))
        self._button(row, 'Flip board', self.flip).pack(side='left', fill='x', expand=True, padx=(4, 0))
        tk.Label(side, text='ENGINE STRENGTH', bg=PANEL, fg=MUTED, font=('Segoe UI', 9, 'bold')).pack(anchor='w', pady=(15, 0))
        tk.Scale(side, from_=0, to=20, orient='horizontal', variable=self.skill, bg=PANEL, fg=TEXT, highlightthickness=0, troughcolor='#304651', activebackground=ACCENT).pack(fill='x')
        tk.Label(side, text='THINK TIME (SECONDS)', bg=PANEL, fg=MUTED, font=('Segoe UI', 9, 'bold')).pack(anchor='w', pady=(5, 0))
        tk.Scale(side, from_=0.1, to=5.0, resolution=0.1, orient='horizontal', variable=self.seconds, bg=PANEL, fg=TEXT, highlightthickness=0, troughcolor='#304651', activebackground=ACCENT).pack(fill='x')
        tk.Label(side, text='MOVE HISTORY', bg=PANEL, fg=MUTED, font=('Segoe UI', 9, 'bold')).pack(anchor='w', pady=(14, 6))
        self.history = tk.Text(side, bg='#101d27', fg=TEXT, relief='flat', height=8, wrap='word', font=('Consolas', 10), padx=10, pady=10, state='disabled')
        self.history.pack(fill='both', expand=True)
        row = tk.Frame(side, bg=PANEL); row.pack(fill='x', pady=(12, 0))
        self._button(row, 'Open PGN', self.open_pgn).pack(side='left', fill='x', expand=True, padx=(0,4))
        self._button(row, 'Save PGN', self.save_pgn).pack(side='left', fill='x', expand=True, padx=(4,0))

    def redraw(self):
        if not hasattr(self, 'canvas'): return
        c = self.canvas; c.delete('all')
        size = min(c.winfo_width(), c.winfo_height())
        if size < 16: return
        sq = size / 8; ox = (c.winfo_width()-size)/2; oy = (c.winfo_height()-size)/2
        self.geometry = (ox, oy, sq)
        board = self.game.board
        last = board.peek() if board.move_stack else None
        targets = self.game.legal_targets(self.selected) if self.selected is not None else set()
        for row in range(8):
            for col in range(8):
                file = 7-col if self.flipped else col
                rank = row if self.flipped else 7-row
                s = chess.square(file, rank); x = ox+col*sq; y = oy+row*sq
                color = LIGHT if (file+rank)%2 else DARK
                if last and s in (last.from_square, last.to_square): color = '#b6c96b' if (file+rank)%2 else '#839d57'
                if s == self.selected: color = '#e5c66b'
                c.create_rectangle(x, y, x+sq, y+sq, fill=color, outline=color)
                if s in targets:
                    r = sq*.11; c.create_oval(x+sq/2-r,y+sq/2-r,x+sq/2+r,y+sq/2+r, fill='#526c5b', outline='')
                piece = board.piece_at(s)
                if piece:
                    # Contrasting fill and outline make both sides legible on either square.
                    c.create_text(x+sq/2, y+sq/2, text=PIECES[piece.symbol()], font=('Segoe UI Symbol', max(15,int(sq*.65))), fill='#f8faf3' if piece.color else '#202b31')
                if col == 0: c.create_text(x+4,y+4, text=str(rank+1), anchor='nw', fill='#344c3d', font=('Segoe UI',8,'bold'))
                if row == 7: c.create_text(x+sq-4,y+sq-3, text=chess.FILE_NAMES[file], anchor='se', fill='#344c3d', font=('Segoe UI',8,'bold'))
        moves = []
        replay = board.root()
        for i, move in enumerate(board.move_stack):
            san = replay.san(move)
            if replay.turn == chess.WHITE: moves.append(f'{replay.fullmove_number}. {san}')
            elif moves: moves[-1] += '  ' + san
            else: moves.append(f'{replay.fullmove_number}... {san}')
            replay.push(move)
        self.history.config(state='normal'); self.history.delete('1.0','end'); self.history.insert('end', '\n'.join(moves)); self.history.see('end'); self.history.config(state='disabled')

    def click(self, event):
        if self.thinking or self.game.board.is_game_over(claim_draw=True) or self.game.board.turn != self.human: return
        ox, oy, sq = self.geometry
        col, row = int((event.x-ox)//sq), int((event.y-oy)//sq)
        if not (0 <= col < 8 and 0 <= row < 8): return
        s = chess.square(7-col if self.flipped else col, row if self.flipped else 7-row)
        board = self.game.board
        if self.selected is not None and s in self.game.legal_targets(self.selected):
            promo = chess.QUEEN
            if board.piece_type_at(self.selected) == chess.PAWN and chess.square_rank(s) in (0,7):
                choice = simpledialog.askstring('Promotion', 'Promote to Q, R, B or N:', initialvalue='Q', parent=self.root)
                if choice is None: return
                promo = {'Q':chess.QUEEN,'R':chess.ROOK,'B':chess.BISHOP,'N':chess.KNIGHT}.get(choice.strip().upper())
                if promo is None:
                    messagebox.showerror('Promotion', 'Choose Q, R, B or N.'); return
            self.game.play(self.selected, s, promo); self.selected = None; self.redraw(); self.advance()
        else:
            piece = board.piece_at(s)
            self.selected = s if piece and piece.color == self.human else None
            self.redraw()

    def advance(self):
        outcome = self.game.board.outcome(claim_draw=True)
        if outcome:
            self.status.set(f'Game over · {outcome.result()} · {outcome.termination.name.replace("_", " ").title()}'); return
        if self.game.board.turn == self.human:
            self.status.set('Your move'); return
        if not self.path:
            self.status.set('Engine not found · set VELTRIX_ENGINE'); return
        self.thinking = True; self.status.set('Stockfish is thinking…')
        generation = self.generation; board = self.game.board.copy(); skill = self.skill.get(); seconds = self.seconds.get(); path = self.path
        def work():
            try:
                # An independent engine per move keeps reset/undo safe while searches finish.
                with chess.engine.SimpleEngine.popen_uci(path) as engine:
                    options = {}
                    if 'Skill Level' in engine.options: options['Skill Level'] = skill
                    if options: engine.configure(options)
                    result = engine.play(board, chess.engine.Limit(time=seconds))
                    self.events.put((generation, result.move, None))
            except Exception as exc:
                self.events.put((generation, None, str(exc)))
        threading.Thread(target=work, daemon=True).start()

    def poll(self):
        try:
            while True:
                generation, move, error = self.events.get_nowait()
                if generation != self.generation: continue
                self.thinking = False
                if error:
                    self.status.set('Engine error · check your engine installation')
                    messagebox.showerror('Engine error', error, parent=self.root)
                elif move in self.game.board.legal_moves:
                    self.game.board.push(move); self.redraw(); self.advance()
                else:
                    self.status.set('Engine returned no legal move')
        except queue.Empty: pass
        self.root.after(100, self.poll)

    def invalidate(self):
        self.generation += 1; self.thinking = False; self.selected = None
    def new_game(self):
        self.invalidate(); self.game = Game(); self.redraw(); self.advance()
    def switch_side(self):
        self.human = not self.human; self.flipped = self.human == chess.BLACK; self.new_game()
    def flip(self):
        self.flipped = not self.flipped; self.redraw()
    def undo(self):
        self.invalidate(); self.game.undo_turn(self.human); self.redraw(); self.advance()
    def open_pgn(self):
        path = filedialog.askopenfilename(filetypes=[('PGN files','*.pgn'),('All files','*.*')])
        if not path: return
        try:
            game = Game(); game.load_pgn(Path(path).read_text(encoding='utf-8-sig'))
        except (OSError, ValueError) as exc:
            messagebox.showerror('Open PGN', str(exc), parent=self.root); return
        self.invalidate(); self.game = game; self.redraw(); self.advance()
    def save_pgn(self):
        path = filedialog.asksaveasfilename(defaultextension='.pgn', filetypes=[('PGN files','*.pgn')])
        if path:
            try: Path(path).write_text(self.game.pgn(), encoding='utf-8')
            except OSError as exc: messagebox.showerror('Save PGN', str(exc), parent=self.root)
    def close(self):
        self.invalidate(); self.root.destroy()


def main():
    root = tk.Tk(); App(root); root.mainloop()

if __name__ == '__main__': main()
