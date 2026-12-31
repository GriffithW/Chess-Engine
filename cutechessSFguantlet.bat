@echo off
"C:\Program Files (x86)\Cute Chess\cutechess-cli.exe" ^
  -engine name=new cmd=versions\engine_v18_kb4_wdl75.exe ^
  -engine name=sf2600 cmd=..\engines\stockfish-19\stockfish.exe option.UCI_LimitStrength=true option.UCI_Elo=2600 ^
  -engine name=sf2800 cmd=..\engines\stockfish-19\stockfish.exe option.UCI_LimitStrength=true option.UCI_Elo=2800 ^
  -engine name=sf3000 cmd=..\engines\stockfish-19\stockfish.exe option.UCI_LimitStrength=true option.UCI_Elo=3000 ^
  -engine name=sf3190 cmd=..\engines\stockfish-19\stockfish.exe option.UCI_LimitStrength=true option.UCI_Elo=3190 ^
  -each proto=uci tc=60+0.6 option.Hash=64 "option.Move Overhead=50" ^
  -tournament gauntlet ^
  -openings file=C:\Users\Gargl\workspace\engines\books\8moves_v3.pgn format=pgn order=random ^
  -repeat -games 2 -rounds 100 ^
  -concurrency 8 -recover -ratinginterval 20 ^
  -pgnout sf_gauntlet.pgn
pause