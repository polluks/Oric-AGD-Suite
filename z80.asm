; Small 6502 helper routines used by the AGD engine (exx, inc_*, etc.)

; Swap register pairs (Z80 EX DE HL -> 6502 EX).
exx:
	lda z80_c
	ldy z80_cp
	sty z80_c
	sta z80_cp
	lda z80_b
	ldy z80_bp
	sty z80_b
	sta z80_bp
	lda z80_e
	ldy z80_ep
	sty z80_e
	sta z80_ep
	lda z80_d
	ldy z80_dp
	sty z80_d
	sta z80_dp
	lda scraddr
	ldy z80_lp
	sty scraddr
	sta z80_lp
	lda scraddr+1
	ldy z80_hp
	sty scraddr+1
	sta z80_hp
	rts

; Increment HL.
inc_hl:
	lda z80_l
	inc z80_l
	bne inc_hl_no_inc_h
	inc z80_h
inc_hl_no_inc_h:
	rts

; Decrement HL.
dec_hl:
	lda z80_l
	bne dec_hl_no_dec_l
	dec z80_h
dec_hl_no_dec_l:
	lda z80_l
	bne dec_hl_done
	dec z80_h
dec_hl_done:
	lda z80_l
	dec z80_l
	rts

; Increment DE.
inc_de:
	lda z80_e
	inc z80_e
	bne inc_de_no_inc_d
	inc z80_d
inc_de_no_inc_d:
	rts

; Decrement DE.
dec_de:
	lda z80_e
	bne dec_de_no_dec_e
	dec z80_d
dec_de_no_dec_e:
	lda z80_e
	dec z80_e
	rts

; Increment IX.
inc_ix:
	lda z80_i
	inc z80_i
	bne inc_ix_no_inc_i
	inc z80_x
inc_ix_no_inc_i:
	rts

; Decrement IX.
dec_ix:
	lda z80_i
	bne dec_ix_no_dec_i
	dec z80_x
dec_ix_no_dec_i:
	lda z80_i
	dec z80_i
	rts
