"""Game rules and notation, independent of the desktop interface."""
import io
import chess
import chess.pgn


class Game:
    def __init__(self):
        self.board = chess.Board()

    def legal_targets(self, square):
        return {move.to_square for move in self.board.legal_moves if move.from_square == square}

    def play(self, source, target, promotion=chess.QUEEN):
        move = chess.Move(source, target, promotion=promotion if self.board.piece_type_at(source) == chess.PAWN and chess.square_rank(target) in (0, 7) else None)
        if move not in self.board.legal_moves:
            return False
        self.board.push(move)
        return True

    def undo_turn(self, human_color):
        if self.board.move_stack:
            self.board.pop()
            if self.board.move_stack and self.board.turn != human_color:
                self.board.pop()

    def pgn(self):
        game = chess.pgn.Game.from_board(self.board)
        game.headers['Event'] = 'Veltrix Chess'
        game.headers['Result'] = self.board.result(claim_draw=True)
        return str(game) + '\n'

    def load_pgn(self, text):
        game = chess.pgn.read_game(io.StringIO(text))
        if game is None or game.errors:
            raise ValueError('Could not read a valid PGN game')
        board = game.board()
        for move in game.mainline_moves():
            board.push(move)
        self.board = board
