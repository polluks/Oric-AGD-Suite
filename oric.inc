;----------------------------------------------------------------------
; Oric-1 / Oric Atmos platform layer for AGD engine
;----------------------------------------------------------------------

; HIRES geometry
	ScreenSize	= 8000		; 200*40
	ScreenRowBytes	= 40

; Variables
fontcol:	.byte $07		; ink attribute (white)
mode:		.byte 0
bCol:		.byte $07,$07,$07,$07,$07,$07,$07,$07,$07,$07,$07,$07,$07,$07,$07,$07
scrptr:		.word 0
scr2:		.word 0

; Addresses / ROM routines
ScreenAddr	= $A000
CharAddress	= $B400		; text charset area (not used for HIRES)
MapAddr		= $9300
ColorAttr	= $A000		; unused, placeholder
AY_REG		= $030F
AY_WRITE	= $F590
ROM_READKBD	= $F561
ROM_KEYBUF	= $02DF

;----------------------------------------------------------------------
; Init: set HIRES attributes and clear screen.
;----------------------------------------------------------------------
init:
	cli
	jsr silence
	; Clear HIRES screen
	jsr cls
	rts

;----------------------------------------------------------------------
; Keyboard / input
;----------------------------------------------------------------------
prskey:
	; wait for a key press using ROM
prskey0:
	jsr kget
	cmp #0
	beq prskey0
	rts

; ktest: test if key (ASCII in A) is currently pressed.
; Returns carry clear if pressed, carry set if not pressed.
; Uses ROM keyboard latch $02DF (updated by ROM IRQ when enabled).
ktest:
	sta xtmp
	jsr ktest_matrix
	bcc ktest_yes
	; fallback to ROM latch
	lda $02DF
	beq ktest_no
	cmp xtmp
	beq ktest_yes
	eor #$20
	cmp xtmp
	beq ktest_yes
ktest_no:
	sec
	rts
ktest_yes:
	clc
	rts

; Matrix scan: look up xtmp ASCII in key table and test AY/VIA.
; Returns C clear if pressed.
ktest_matrix:
	ldx #63
ktest_m1:
	lda keytab_oric,x
	beq ktest_mnext
	cmp xtmp
	beq ktest_mfound
	; case-insensitive
	eor #$20
	cmp xtmp
	beq ktest_mfound
ktest_mnext:
	dex
	bpl ktest_m1
	sec
	rts
ktest_mfound:
	; x = col*8 + row
	txa
	and #7
	tay			; row bit index
	txa
	lsr a
	lsr a
	lsr a
	sta tmp2		; col 0-7
	; build row bit mask
	lda #1
	cpy #0
	beq ktest_mbit
ktest_mbitl:
	asl a
	dey
	bne ktest_mbitl
ktest_mbit:
	eor #$FF		; active low for AY port A
	sta tmp1		; row mask

	sei
	lda #$0E		; AY register 14 (port A)
	sta $030F
	lda #$FF
	sta $030C
	lda #$DD
	sta $030C		; port A output
	lda tmp1
	sta $030F		; row mask
	lda #$FD
	sta $030C
	lda tmp2		; column
	sta $0300		; select column on port B
	nop
	nop
	lda $0300
	cli
	and #$08
	bne ktest_mno		; bit 3 set = not pressed
	clc
	rts
ktest_mno:
	sec
	rts

; kget: return key in A (0 if none).
kget:
	lda $0208		; ROM keybuffer count
	beq kget_none
	ldx #0
	lda $0272,x		; first key in buffer
	pha
	; consume
	dec $0208
	beq kget_done
	; shift buffer (simple: just move second to first if present)
	lda $0273
	sta $0272
kget_done:
	pla
	rts
kget_none:
	lda #0
	rts

joyinit:
	rts

joy1scan:
	; IJK/PASE joystick read (left). Returns AGD active-low bits:
	; bit0=right, bit1=left, bit2=down, bit3=up, bit4=fire (0=pressed).
	jsr joyread_combined
	ora #$E0
	rts

joy2scan:
	; Right side uses same VIA port A mapping on IJK when selected;
	; without side-select hardware this reads the same lines.
	jsr joyread_combined
	ora #$E0
	rts

; Read VIA Port A and map both IJK and PASE/Altai layouts.
joyread_combined:
	lda $0301		; VIA Port A (active low)
	sta tmp2
	lda #$FF
	sta xtmp

	; --- IJK: bit0=right, bit1=left, bit2=fire, bit3=down, bit4=up
	lda tmp2
	and #$01		; right
	bne @ijk_l
	lda xtmp
	and #<~$01
	sta xtmp
@ijk_l:
	lda tmp2
	and #$02		; left
	bne @ijk_f
	lda xtmp
	and #<~$02
	sta xtmp
@ijk_f:
	lda tmp2
	and #$04		; fire
	bne @ijk_d
	lda xtmp
	and #<~$10
	sta xtmp
@ijk_d:
	lda tmp2
	and #$08		; down
	bne @ijk_u
	lda xtmp
	and #<~$04
	sta xtmp
@ijk_u:
	lda tmp2
	and #$10		; up
	bne @pase

	lda xtmp
	and #<~$08
	sta xtmp

@pase:
	; --- PASE/Altai: bit0=left, bit1=right, bit3=down, bit4=up, bit5=fire
	lda tmp2
	and #$01		; left
	bne @p_r
	lda xtmp
	and #<~$02
	sta xtmp
@p_r:
	lda tmp2
	and #$02		; right
	bne @p_d
	lda xtmp
	and #<~$01
	sta xtmp
@p_d:
	lda tmp2
	and #$08		; down
	bne @p_u
	lda xtmp
	and #<~$04
	sta xtmp
@p_u:
	lda tmp2
	and #$10		; up
	bne @p_f
	lda xtmp
	and #<~$08
	sta xtmp
@p_f:
	lda tmp2
	and #$20		; fire
	bne @done
	lda xtmp
	and #<~$10
	sta xtmp
@done:
	lda xtmp
	rts

;----------------------------------------------------------------------
; Timing
;----------------------------------------------------------------------
delay:
	; A = number of 1/50s frames to wait
	sta tmp1
delay_loop:
	jsr vsync
	dec tmp1
	bne delay_loop
	rts

vsync:
	; VSync hack: wait for ROM 100Hz clock ticks (IRQ must be enabled).
	; Two ticks ~= 50Hz frame.
	pha
	lda $0276		; ROM 1/100s clock low byte
vsync_w1:
	cmp $0276
	beq vsync_w1
	lda $0276
vsync_w2:
	cmp $0276
	beq vsync_w2
	pla
	rts

;----------------------------------------------------------------------
; Screen address calculation for pixel coords (dispx,dispy)
; Used by sprites and plot.
; dispx = pixel X (0-based), dispy = pixel Y (0-based)
;----------------------------------------------------------------------
scadd:
	; scraddr = ScreenBase + dispy*40 + (dispx>>3) + PlayfieldX
	ldx dispy
	lda SCADTB_lb,x
	sta scraddr
	lda SCADTB_hb,x
	sta scraddr+1
	lda dispx
	lsr a
	lsr a
	lsr a			; byte column
	clc
	adc #PlayfieldX
	adc scraddr
	sta scraddr
	bcc :+
	inc scraddr+1
:
	rts

;----------------------------------------------------------------------
; nline: advance scraddr by 40 (next scanline)
;----------------------------------------------------------------------
nline:
	clc
	lda scraddr
	adc #40
	sta scraddr
	bcc :+
	inc scraddr+1
:
	rts

;----------------------------------------------------------------------
; dline: draw one sprite row (2 source bytes -> 3 screen bytes) with runtime
; horizontal shift. z80_de points to sprite data (2 bytes/row). sprshft=0..5.
; Advances z80_de by 2.
;----------------------------------------------------------------------
dline:
	ldy #0
	lda (z80_de),y
	and #$3f
	sta tmp1		; b0 (left 6 pixels)
	iny
	lda (z80_de),y
	and #$3f
	sta tmp2		; b1 (right 6 pixels)

	; build 18-bit window: val = (b0b1) << (6-sprshft)
	lda #0
	sta sprtmp2		; hi/third byte
	lda sprshft
	sta xtmp
	; amount = 6 - sprshft
	lda #6
	sec
	sbc xtmp
	tax			; shift count (1..6)
	beq dline_shift_done
dline_shift_loop:
	asl tmp2
	rol tmp1
	rol sprtmp2
	dex
	bne dline_shift_loop
dline_shift_done:
	; out0 = sprtmp2 & 3f, out1 = tmp1 & 3f, out2 = tmp2 & 3f
	lda sprtmp2
	and #$3f
	ora #$40
	sta sprtmp2		; out0
	lda tmp1
	and #$3f
	ora #$40
	sta tmp1		; out1
	lda tmp2
	and #$3f
	ora #$40
	sta tmp2		; out2

	ldy #0
	lda sprtmp2
	eor (scraddr),y
	ora #$40
	sta (scraddr),y
	iny
	lda tmp1
	eor (scraddr),y
	ora #$40
	sta (scraddr),y
	iny
	lda tmp2
	eor (scraddr),y
	ora #$40
	sta (scraddr),y

	; advance sprite pointer by 2
	clc
	lda z80_e
	adc #2
	sta z80_e
	bcc :+
	inc z80_d
:
	rts

;----------------------------------------------------------------------
; sspria/ssprib/sspric: draw/erase sprites (16 rows x 3 bytes)
; gsprad/gspran set up z80_de and scraddr and dispx/dispy.
;----------------------------------------------------------------------
sspria:
	jsr gsprad
sspria_draw:
	lda #16
	sta line_cnt
sspria_row:
	jsr dline
	jsr nline
	dec line_cnt
	bne sspria_row
	rts

ssprib:
	jsr gspran
	jmp sspria_draw

sspric:
	; erase old then draw new (simple version)
	jsr gsprad
	lda #16
	sta line_cnt
sspric_old:
	jsr dline
	jsr nline
	dec line_cnt
	bne sspric_old
	jsr gspran
	lda #16
	sta line_cnt
sspric_new:
	jsr dline
	jsr nline
	dec line_cnt
	bne sspric_new
	rts

;----------------------------------------------------------------------
; sprite: draw 16x16 object sprite at dispx,dispy.
; HL (z80_l/h) points to sprite graphic data (16 rows * 2 bytes).
;----------------------------------------------------------------------
sprite:
	stx xtmp
	lda z80_l
	sta z80_e
	lda z80_h
	sta z80_d
	lda dispx
	and #7
	tax
	lda shift_tab,x
	sta sprshft
	jsr scadd
	lda #16
	sta line_cnt
sprite_row:
	jsr dline
	jsr nline
	dec line_cnt
	bne sprite_row
	ldx xtmp
	rts

;----------------------------------------------------------------------
; pchar: draw character in A at (dispx,dispy) cell coords.
; Font is 8 bytes/char, each byte already $40|6-bit pattern.
;----------------------------------------------------------------------
pchar:
	sta fntaddr
	lda #0
	sta fntaddr+1
	; *8
	asl fntaddr
	rol fntaddr+1
	asl fntaddr
	rol fntaddr+1
	asl fntaddr
	rol fntaddr+1
	clc
	lda fntaddr
	adc #<font
	sta fntaddr
	lda fntaddr+1
	adc #>font
	sta fntaddr+1

	jsr gprad
	ldx #0
pchar_row:
	ldy #0
	lda (fntaddr),y
.if iflag
	eor #$3f
	ora #$40
.endif
	sta (scraddr),y
	; next font byte
	inc fntaddr
	bne :+
	inc fntaddr+1
:
	; next screen row
	clc
	lda scraddr
	adc #40
	sta scraddr
	bcc :+
	inc scraddr+1
:
	inx
	cpx #8
	bne pchar_row
	rts

;----------------------------------------------------------------------
; screen helpers used by some code paths
;----------------------------------------------------------------------
screeninit:
setpal:
	rts

;----------------------------------------------------------------------
; AY-3-8912 sound (Oric VIA/AY)
;----------------------------------------------------------------------
sndtyp:	.byte 0
sndtmp:	.byte 0

; ay_out: write value in X to AY register in A
ay_out:
	pha
	php
	sei
	sta $030F		; select AY register
	tay
	txa
	ldx #$FF
	stx $030C		; port A output
	sta $030F		; write value
	lda #$DD
	sta $030C		; latch
	lda #$FD
	sta $030C		; inactive
	plp
	pla
	rts

; Called from engine plsnd when sndtyp != 0.
ay_fx:
	lda sndtyp
	beq ay_fx_done
	; simple tone: period from sndtyp, volume from sndtyp high bits
	lda #0
	ldx sndtyp
	jsr ay_out		; period low
	lda #1
	ldx #0
	jsr ay_out		; period high
	lda #8
	ldx #$0C		; volume
	jsr ay_out
	lda #7
	ldx #$3E		; tone A on
	jsr ay_out
	dec sndtyp
	bne ay_fx_done
	jsr silence
ay_fx_done:
	rts

silence:
	lda #7
	ldx #$3F		; all channels/noise off, ports input
	jsr ay_out
	lda #8
	ldx #0
	jsr ay_out
	lda #9
	ldx #0
	jsr ay_out
	lda #10
	ldx #0
	jsr ay_out
	rts

; Simple beep: A=pitch (period low), X=duration
beep:
	sta tmp1
	stx tmp2
	lda #0
	ldx tmp1
	jsr ay_out		; reg 0 = period low
	lda #1
	ldx #0
	jsr ay_out		; reg 1 = period high
	lda #8
	ldx #$0F		; volume max
	jsr ay_out
	lda #7
	ldx #$3E		; enable tone A only
	jsr ay_out
beep_wait:
	ldy #$40
beep_w2:
	dey
	bne beep_w2
	dec tmp2
	bne beep_wait
	jmp silence

keytab_oric:
	; 8 cols * 8 rows, index = col*8+row (matches Oricutron keytab order)
	.byte '7','n','5','v',0,'1','x','3'
	.byte 'j','t','r','f',0,27,'q','d'
	.byte 'm','6','b','4',0,'z','2','c'
	.byte 'k','9',';',45,39,0,92,44
	.byte 32,'.',0,11,0,8,10,9
	.byte 'u','i','o','p',0,127,93,91
	.byte 'y','h','g','e',0,'a','s','w'
	.byte '8','l','0','/',0,13,'`','='

; scratch byte for gaadd
shrbuf:	.byte 0
