;----------------------------------------------
; Common AGD engine
; Oric AGD port build wrapper
;----------------------------------------------

	.DEFINE asm_code $0500
	.DEFINE header 0

	.DEFINE mflag 1
	.DEFINE pflag 1
	.DEFINE sflag 1
	.DEFINE iflag 0
	.DEFINE dflag 0
	.DEFINE cflag 0
	.DEFINE oflag 1
	.DEFINE lflag 1
	.DEFINE bflag 0
	.DEFINE rflag 1
	.DEFINE aflag 0
	.DEFINE xflag 0
	.DEFINE modelflag 1

	.include "z80-zp.inc"

	.segment "ZEROPAGE"
	.include "engine-zp.inc"

	.segment "CODE"
main:
	.include "ALIEN_engine.inc"
	.include "oric.inc"
	.include "z80.asm"

	.segment "GAMEDATA"
	.include "ALIEN_data.inc"

eind_asm:
eop:
