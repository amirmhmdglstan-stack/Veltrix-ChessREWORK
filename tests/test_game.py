import unittest
import chess
from veltrix.game import Game


class GameTests(unittest.TestCase):
    def test_legal_and_illegal_moves(self):
        game = Game()
        self.assertIn(chess.E4, game.legal_targets(chess.E2))
        self.assertFalse(game.play(chess.E2, chess.E5))
        self.assertTrue(game.play(chess.E2, chess.E4))
        self.assertEqual(game.board.turn, chess.BLACK)

    def test_undo_turn_and_pending_move(self):
        game = Game()
        game.play(chess.E2, chess.E4)
        game.undo_turn(chess.WHITE)
        self.assertEqual(game.board, chess.Board())
        game.play(chess.E2, chess.E4); game.play(chess.E7, chess.E5)
        game.undo_turn(chess.WHITE)
        self.assertEqual(game.board, chess.Board())

    def test_black_undo_opening(self):
        game = Game()
        game.play(chess.E2, chess.E4)
        game.undo_turn(chess.BLACK)
        self.assertEqual(game.board, chess.Board())

    def test_promotion(self):
        game = Game(); game.board = chess.Board('7k/P7/8/8/8/8/8/7K w - - 0 1')
        self.assertTrue(game.play(chess.A7, chess.A8, chess.KNIGHT))
        self.assertEqual(game.board.piece_type_at(chess.A8), chess.KNIGHT)

    def test_pgn_roundtrip(self):
        game = Game(); game.play(chess.E2, chess.E4); game.play(chess.E7, chess.E5)
        loaded = Game(); loaded.load_pgn(game.pgn())
        self.assertEqual(loaded.board.fen(), game.board.fen())

    def test_invalid_pgn(self):
        game = Game()
        with self.assertRaises(ValueError): game.load_pgn('')

if __name__ == '__main__': unittest.main()
