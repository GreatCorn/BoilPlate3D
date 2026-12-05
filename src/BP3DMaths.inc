;
;   BP3DMaths.inc
;   Version 0.9bc1
;   BP3D common math (REAL4 (x87 FPU / SSE) & SDWORD) functions extension.
;   Is available for independent importing without main BP3D.
;
;   Copyright (c) 2025-2026 Yevhenii Ionenko (aka GreatCorn).
;   All rights reserved.
;   Licensed under the terms of the MIT license (see ..\LICENSE.txt).
;

IFNDEF BP3D_MATHS_INC
BP3D_MATHS_INC EQU <1>

IFNDEF BP3D_TYPEDEF_INC
	include BP3DTypedef.inc
ENDIF

; -----	INTERFACE -----
;   Available compile-time symbolic macros to define (EQU) before including 
; BP3DMaths, for additional or alternative functionality in the build:
;
;   BP_LERP_UNCLAMPED - Do not clamp T value when interpolating with lerp. May
; result in overshoot or destabilization jitter behaviour on lower FPS.
;
;   BP_RAND_PARKMILLER - Use the Park-Miller pseudo-random number generation
; algorithm. Is slower than the now default Mulberry32-based one.
;
;   BP_RAND_XOROSHIRO32 - Use the Xoroshiro32 pseudo-random number generation
; algorithm. Is faster than the now default Mulberry32-based one, but
; implemented poorly due to backwards-compatibility and may often produce
; repetitive patterns.
;
;   BP_USE_SSE - Use SSE for floating point calculations instead of x87 FPU.
; This feature isn't enabled by default if .xmm is specified in the main header
; because it's still WIP and MASM doesn't like SSE very much, producing crashes
; in seemingly random places (that's what you get when you shove a newer
; instruction set into an ancient dumbfuck assembler).

; ----- CONSTANTS -----
; FPU control word interrupt mask field flags
FPU_EXCEPTION_PRECISION		EQU 0000000000100000b	; Precision mask
FPU_EXCEPTION_UNDERFLOW		EQU 0000000000010000b	; Underflow mask
FPU_EXCEPTION_OVERFLOW		EQU 0000000000001000b	; Overflow mask
FPU_EXCEPTION_ZERO_DIVIDE	EQU 0000000000000100b	; Zero divide mask
FPU_EXCEPTION_DENORMALIZED	EQU 0000000000000010b	; Denormalized operand mask
FPU_EXCEPTION_INVALID		EQU 0000000000000001b	; Invalid operation mask

; FPU control word precision control field values
FPU_PRECISION_REAL4		EQU 0000000000000000b	; REAL4 (24 bits)
FPU_PRECISION_REAL8		EQU 0000001000000000b	; REAL8 (53 bits)
FPU_PRECISION_REAL10	EQU 0000001100000000b	; REAL10 (64 bits) 

; FPU control word rounding control field values
FPU_ROUND_TRUNC	EQU 0000110000000000b	; Truncate (toward 0)
FPU_ROUND_CEIL	EQU 0000100000000000b	; Round up (toward +infinity)
FPU_ROUND_FLOOR	EQU 0000010000000000b	; Round down (toward -infinity)
FPU_ROUND_ROUND	EQU 0000000000000000b	; Round to nearest (default)

; IEEE 754 float constants
FLT_INF		EQU 7F800000h	; +Infinity
FLT_INFN	EQU 0FF800000h	; -Infinity
FLT_NEG		EQU 80000000h	; -0 (negative flag, useful for cmp without FPU)

.CONST
D2R			REAL4	0.017453292		; Degrees to radians multiplier
R2D			REAL4	57.29578		; Radians to degrees multiplier
R2I			REAL4	0.6366197		; Radians to integer (2/Pi)
PI			REAL4	3.141592653		; Pi	(180 deg)
PIN			REAL4	-3.141592653	; -Pi	(-180 deg)
PIHalf		REAL4	1.570796326		; Pi/2	(90 deg)
PIHalfN		REAL4	-1.570796326	; -Pi/2	(-90 deg)
PIQuarter	REAL4	0.785398163		; Pi/4	(45 deg)
PIQuarterN	REAL4	-0.785398163	; -Pi/4	(-45 deg)
PI2			REAL4	6.283185307		; Pi*2	(360 deg)
flInf		DWORD	FLT_INF			; Data field of FLT_INF
flInfN		DWORD	FLT_INFN		; Data field of FLT_INFN
flRandMul	DWORD	33800000h		; 2^-24

; ----- DATA FIELDS -----
.DATA?
nRandSeed DWORD ?

; ----- IMPLEMENTATION -----
.CODE

; Prototype procedure declarations (for potential forward usage in unit)
fcmpP			PROTO
flAcos			PROTO :REAL4
flAsin			PROTO :REAL4
flAngle			PROTO :REAL4
flClamp			PROTO :REAL4, :REAL4, :REAL4
flDistance		PROTO :REAL4, :REAL4
flFrac			PROTO :REAL4
flInRange		PROTO :REAL4, :REAL4, :REAL4
flLerp			PROTO :REAL4, :REAL4, :REAL4
flLerpAngle		PROTO :REAL4, :REAL4, :REAL4
flMax			PROTO :REAL4, :REAL4
flMin			PROTO :REAL4, :REAL4
flMove			PROTO :REAL4, :REAL4, :REAL4
flRand			PROTO
flRandRange		PROTO :REAL4, :REAL4
flRepeat		PROTO :REAL4, :REAL4
flSign			PROTO :REAL4
fpuGetException	PROTO
fpuGetStackTop	PROTO
fpuSetInterrupt	PROTO :WORD
fpuSetPrecision	PROTO :WORD
fpuSetRounding	PROTO :WORD
nRand			PROTO :DWORD
intAbs 			PROTO :SDWORD
intClamp 		PROTO :SDWORD, :SDWORD, :SDWORD
intDistance 	PROTO :SDWORD, :SDWORD
intInRange	 	PROTO :SDWORD, :SDWORD, :SDWORD
intRandRange 	PROTO :SDWORD, :SDWORD
intSign 		PROTO :SDWORD
nRand 			PROTO :DWORD
nRandLocal 		PROTO :DWORD, :BPPtr
nRandomize 		PROTO

;   Immediate REAL4 to reusable data field (format fl+int+n+frac(+N)).
f MACRO val:REQ
	LOCAL min,dot,num,frac,sym,txt
	min INSTR <val>,<->	
	dot INSTR <val>,<.>
	IF dot
		num SUBSTR <val>,min+1,dot-min-1
		frac SUBSTR <val>,dot+1
	ELSE
		num SUBSTR <val>,min+1
		frac EQU <0>
	ENDIF
	
	IF min
		sym CATSTR <fl>,num,<n>,frac,<N>
	ELSE
		sym CATSTR <fl>,num,<n>,frac
	ENDIF
	
	%IFNDEF sym
		;%ECHO Declaring REAL4 variable with name sym
		.DATA
		ALIGN 4
		IF dot
			sym REAL4 val
		ELSE
			sym REAL4 val&.0
		ENDIF
		.CODE
	ENDIF
	
	EXITM <sym>
ENDM

;   Float comparison macro. Carry? is cmp1<cmp2. Zero? is cmp==cmp2. If cmp2 is
; empty, compare against 0. 'Inspired' by jj2007's macro.
fcmp MACRO cmp1:REQ, cmp2
	; Load compare arguments
	IFDEF BP_USE_SSE
	IF ((OPATTR (cmp1)) and 34) EQ 34
		movss XMM0, cmp1	; First arg is a mem real
	ELSEIF (OPATTR (cmp1)) and 16
		movd XMM0, cmp1		; First arg is a register
	ELSE
		mov eax, cmp1		; First arg is an imm val
		movd XMM0, eax
	ENDIF
	IFB <cmp2>
		xorps XMM1, XMM1	; Second arg is 0
	ELSE
		IF ((OPATTR (cmp2)) and 34) EQ 34
			movss XMM1, cmp2	; Second arg is a mem real
		ELSEIF (OPATTR (cmp2)) and 16
			movd XMM1, cmp2		; Second arg is a register
		ELSE
			mov eax, cmp2		; Second arg is an imm val
			movd XMM1, eax
		ENDIF
	ENDIF
	ucomiss XMM0, XMM1
	ELSE
	IFB <cmp2>
		fldz	; No second arg, compare against 0
	ELSE
		IF ((OPATTR (cmp2)) and 34) EQ 34
			fld cmp2	; Second arg is a mem real
		ELSE
			; Second arg is an imm or reg, load from stack
			push cmp2
			fld REAL4 PTR [psp]
			;pop pax
			add psp, SIZEOF BPPtr
			
			;oa TEXTEQU %(OPATTR (cmp2))
			;%ECHO fcmp cmp1, cmp2	OPATTR cmp2 is oa
		ENDIF
	ENDIF
	IF ((OPATTR (cmp1)) and 34) EQ 34
		fld cmp1	; First arg is a mem real
	ELSE
		; First arg is an imm or reg, load from stack
		push cmp1
		fld REAL4 PTR [psp]
		;pop pax
		add psp, SIZEOF BPPtr
			
		;oa TEXTEQU %(OPATTR (cmp1))
		;%ECHO fcmp cmp1, cmp2	OPATTR cmp1 is oa
	ENDIF
	
	IF @Cpu and BP_CPU_686	; .686 has fcomip
		fcomip st, st(1)
		fstp st
	ELSE
		;ffree st(7)
		call fcmpP
	ENDIF
	ENDIF
ENDM

;   Compares FPU st(0) with st(1) by fcom. Is called if CPU is < 686 by fcmp.
; See fcmp for flag results.
fcmpP BPPROC
	fcompp
	fnstsw ax
	
	push pax
	and ax, 4000h
	xor ax, 4000h
	
	test ax, ax
	pop pax
	
	bt ax, 8
	ret
fcmpP ENDP

;   Return the absolute of Val in eax.
;   Val:REAL4 - value to get the absolute of.
flAbs BPPROC Val:REAL4
	mov eax, Val
	and eax, 7FFFFFFFh
	ret
flAbs ENDP

;   Calculate arccosine of Val.
;   Val:REAL4 - angle to find the arccosine of.
flAcos BPPROC Val:REAL4
	;   TODO - SSE, requires implementing atan2
	fld Val
	fld1
	fld st(1)
	fmul st, st
	fsub
	fsqrt
	fxch
	fpatan
	fstp Val
	mov eax, Val
	ret
flAcos ENDP

;   Calculate arcsine of Val.
;   Val:REAL4 - angle to find the arcsine of.
flAsin BPPROC Val:REAL4
	;   TODO - SSE, same as acos
	fld Val
	fld1
	fld st(1)
	fmul st, st
	fsub
	fsqrt
	fpatan
	fstp Val
	mov eax, Val
	ret
flAsin ENDP

;   Wrap an angle (-PI - PI, in radians) and return in eax. Useful for angle 
; interpolation.
;   Val:REAL4 - angle (in radians) to wrap.
flAngle BPPROC Val:REAL4
	fcmp Val, PI
	.IF (!Carry?)	; Val > PI
		IFDEF BP_USE_SSE
		movss XMM0, Val
		subss XMM0, PI2
		movss Val, XMM0
		ELSE
		fld Val
		fsub PI2
		fstp Val
		ENDIF
	.ENDIF
	fcmp Val, PIN
	.IF (Carry?)	; Val < -PI
		IFDEF BP_USE_SSE
		movss XMM0, Val
		addss XMM0, PI2
		movss Val, XMM0
		ELSE
		fld Val
		fadd PI2
		fstp Val
		ENDIF
	.ENDIF
	
	mov eax, Val
	ret
flAngle ENDP

;   Clamp Val to range of [Min - Max] and return result in eax.
;   Val:REAL4 - value to clamp.
;   Min:REAL4 - minimum clamp range value.
;   Max:REAL4 - maximum clamp range value.
flClamp BPPROC Val:REAL4, Min:REAL4, Max:REAL4
	fcmp Val, Max
	.IF (!Carry?)		; X > X1
		mov eax, Max
		ret
	.ELSE
		fcmp Val, Min
		.IF (Carry?)	; X < X1
			mov eax, Min
			ret
		.ENDIF
	.ENDIF
	mov eax, Val
	ret
flClamp ENDP

;   Calculate scalar distance between From and To and return result in eax.
;   From:REAL4 - the first point, to calculate the distance from.
;   To:REAL4 - the second point, to calculate the distance to.
flDistance BPPROC From:REAL4, To:REAL4
	IFDEF BP_USE_SSE
	movss XMM0, From
	subss XMM0, To
	movd eax, XMM0
	and eax, 7FFFFFFFh
	ELSE
	fld From
	fsub To
	fabs
	fstp From
	mov eax, From
	ENDIF
	ret
flDistance ENDP

;   Separate the fractional part of a value and return in eax (trunc-based).
;   Val:REAL4 - value to take the fractional part from.
flFrac BPPROC Val:REAL4
	IFDEF BP_USE_SSE
	movss XMM0, Val
	cvttss2si eax, XMM0
	cvtsi2ss XMM1, eax
	subss XMM0, XMM1
	movd eax, XMM0
	ELSE
	LOCAL cw:WORD
	
	fnstcw cw
	push cw
	or cw, FPU_ROUND_TRUNC
	fldcw cw
	
	fld Val
	fld st
	frndint
	fsub
	fstp Val
	
	pop cw
	fldcw cw
	
	mov eax, Val
	ENDIF
	ret
flFrac ENDP

;   Check if Val is in the range of [Min - Max] and return result in pax (TRUE /
; FALSE).
;   Val:REAL4 - value to check.
;   Min:REAL4 - minimum range value.
;   Max:REAL4 - maximum range value.
flInRange BPPROC Val:REAL4, Min:REAL4, Max:REAL4
	fcmp Val, Min
	.IF (!Carry?) || (Zero?)
		fcmp Val, Max
		.IF (Carry?) || (Zero?)
			mov pax, TRUE
			ret
		.ENDIF
	.ENDIF
	mov pax, FALSE
	ret
flInRange ENDP

;   Linearly interpolate between A and B by T and return result in eax.
;   A:REAL4 - starting value.
;   B:REAL4 - destination value.
;   T:REAL4 - interpolation value between the two.
flLerp BPPROC A:REAL4, B:REAL4, T:REAL4
	IFNDEF BP_LERP_UNCLAMPED
		fcmp T, f(1)
		.IF (!Carry?) || (Zero?)
			mov eax, B
			ret
		.ENDIF
		fcmp T
		.IF (Carry?) || (Zero?)
			mov eax, A
			ret
		.ENDIF
	ENDIF
	
	IFDEF BP_USE_SSE
	movss XMM0, B
	subss XMM0, A
	mulss XMM0, T
	addss XMM0, A
	movd eax, XMM0	
	ELSE
	fld B
	fsub A
	fmul T
	fadd A
	fstp A
	
	mov eax, A
	ENDIF
	ret
flLerp ENDP

;   Linearly interpolate between A and B by T with proper angle wrapping (in
; radians) and return result in eax.
;   A:REAL4 - starting value.
;   B:REAL4 - destination value.
;   T:REAL4 - interpolation value between the two.
flLerpAngle BPPROC A:REAL4, B:REAL4, T:REAL4
	LOCAL _Ang:REAL4
	IFNDEF BP_LERP_UNCLAMPED
		fcmp T, f(1)
		.IF (!Carry?) || (Zero?)
			mov eax, B
			ret
		.ENDIF
		fcmp T
		.IF (Carry?) || (Zero?)
			mov eax, A
			ret
		.ENDIF
	ENDIF
	
	IFDEF BP_USE_SSE
	movss XMM0, B
	subss XMM0, A
	movd eax, XMM0
	invoke flAngle, eax
	movd XMM0, eax
	mulss XMM0, T
	addss XMM0, A
	movd eax, XMM0
	ELSE	
	fld B
	fsub A
	fstp _Ang
	invoke flAngle, _Ang
	mov _Ang, eax
	fld _Ang
	fmul T
	fadd A
	fstp A
	
	mov eax, A
	ENDIF
	ret
flLerpAngle ENDP

;   Return the maximum of the A and B values in eax.
;   A:REAL4 - first value.
;   B:REAL4 - second value.
flMax BPPROC A:REAL4, B:REAL4
	fcmp A, B
	.IF (Carry?)
		mov eax, B
	.ELSE
		mov eax, A
	.ENDIF
	ret
flMax ENDP

;   Return the minimum of the A and B values in eax.
;   A:REAL4 - first value.
;   B:REAL4 - second value.
flMin BPPROC A:REAL4, B:REAL4
	fcmp A, B
	.IF (Carry?)
		mov eax, A
	.ELSE
		mov eax, B
	.ENDIF
	ret
flMin ENDP

;   Move From toward To by T and return result in eax.
;   From:REAL4 - starting value.
;   To:REAL4 - destination value.
;   T:REAL4 - the amount to move by.
flMove BPPROC From:REAL4, To:REAL4, T:REAL4
	LOCAL Dist:REAL4	
	invoke flDistance, From, To
	mov Dist, eax
	fcmp Dist, T
	.IF (Carry?)	; Dist < T
		mov eax, To
		ret
	.ENDIF
	
	IFDEF BP_USE_SSE
	movss XMM0, To
	subss XMM0, From
	movd eax, XMM0
	invoke flSign, eax
	movd XMM0, eax
	mulss XMM0, T
	addss XMM0, From
	movd eax, XMM0
	ELSE
	fld To
	fsub From
	fstp Dist
	invoke flSign, Dist
	mov Dist, eax
	fld Dist
	fmul T
	fadd From
	fstp Dist
	
	mov eax, Dist
	ENDIF
	ret
flMove ENDP

;   Move from angle From toward angle To by T and return result in eax.
;   From:REAL4 - starting angle.
;   To:REAL4 - destination angle.
;   T:REAL4 - the amount to move by.
flMoveAngle BPPROC From:REAL4, To:REAL4, T:REAL4
	LOCAL Delta:REAL4, Dist:REAL4
	invoke flAngle, From
	mov From, eax
	invoke flAngle, To
	mov To, eax
	
	IFDEF BP_USE_SSE
	movss XMM0, To
	subss XMM0, From
	movd eax, XMM0
	ELSE
	fld To
	fsub From
	fstp Delta
	mov eax, Delta
	ENDIF
	invoke flAngle, eax
	mov Delta, eax
	
	and eax, 7FFFFFFFh	; abs
	mov Dist, eax
	fcmp Dist, T
	.IF (Carry?)
		mov eax, To
		ret
	.ENDIF
	
	IFDEF BP_USE_SSE
	movd XMM0, From
	.IF (Delta & FLT_NEG)
		subss XMM0, T
	.ELSE
		addss XMM0, T
	.ENDIF
	movd eax, XMM0
	ELSE
	fld From
	.IF (Delta & FLT_NEG)
		fsub T
	.ELSE
		fadd T
	.ENDIF
	fstp Dist
	mov eax, Dist
	ENDIF
	invoke flAngle, eax
	ret
flMoveAngle ENDP

;   Returns a random REAL4 in range [0.0 - 1.0) in eax.
flRand BPPROC
	IFDEF BP_USE_SSE
	invoke nRand, 1 shl 24
	cvtsi2ss XMM0, eax
	mulss XMM0, flRandMul
	movd eax, XMM0
	ELSE
	LOCAL _Val:REAL4
	
	invoke nRand, 1 shl 24
	mov _Val, eax
	fild _Val
	fmul flRandMul
	fstp _Val
	mov eax, _Val
	ENDIF
	ret
flRand ENDP

;   Returns a random REAL4 in range [Min - Max) in eax.
;   Min:REAL4 - minimum random range value.
;   Max:REAL4 - maximum random range value.
flRandRange BPPROC Min:REAL4, Max:REAL4
	IFDEF BP_USE_SSE
	invoke nRand, 1 shl 24
	movss XMM0, Max
	subss XMM0, Min
	cvtsi2ss XMM1, eax
	mulss XMM0, flRandMul
	mulss XMM0, XMM1
	addss XMM0, Min
	movd eax, XMM0
	ELSE
	LOCAL _Val:REAL4
	
	invoke nRand, 1 shl 24
	mov _Val, eax	; Val * (Max - Min) + Min
	fld Max
	fsub Min
	fild _Val
	fmul flRandMul
	fmul
	fadd Min
	fstp _Val
	mov eax, _Val
	ENDIF
	ret
flRandRange ENDP

;   Repeat Val through the range of [0.0 - Max] and return result in eax.
;   Val:REAL4 - value to be repeated.
;   Max:REAL4 - maximum range value.
flRepeat BPPROC Val:REAL4, Max:REAL4
	IFDEF BP_USE_SSE
	movss XMM0, Val
	divss XMM0, Max
	cvttss2si eax, XMM0
	cvtsi2ss XMM1, eax
	movss XMM0, Val
	subss XMM0, XMM1
	mulss XMM0, Max
	movd eax, XMM0
	invoke flClamp, eax, 0, Max
	ELSE
	LOCAL cw:WORD
	fnstcw cw
	push cw
	or cw, FPU_ROUND_FLOOR
	fldcw cw
	
	fld Val
	fdiv Max
	frndint
	fmul Max
	fsubr Val
	fstp Val
	
	pop cw
	fldcw cw
	
	invoke flClamp, Val, 0, Max
	ENDIF
	ret
flRepeat ENDP

;   Return the sign (-1.0 | 0.0 | 1.0) of Val in eax.
;   Val:REAL4 - value to get the sign of.
flSign BPPROC Val:REAL4
	.IF (Val == FLT_NEG) || !(Val)
		xor eax, eax
		ret
	.ENDIF
	.IF (Val & FLT_NEG)
		mov eax, f(-1.0)
	.ELSE
		mov eax, f(1.0)
	.ENDIF
	ret
flSign ENDP

;   Return the FPU exceptions status (FPU_EXCEPTION_* flags bitmask) in eax.
fpuGetException BPPROC
	xor eax, eax
	fnstsw ax
	and ax, 0000000000111111b
	ret
fpuGetException ENDP

;   Return the FPU stack top register (st) index in eax.
fpuGetStackTop BPPROC
	xor eax, eax
	fnstsw ax
	and ax, 0011100000000000b
	shr ax, 11
	ret
fpuGetStackTop ENDP

;   Set the FPU interrupt masks (from FPU_EXCEPTION_*).
;   IM:WORD - bitmask of ORed FPU_EXCEPTION_* flags, gets inverted before FLDCW.
fpuSetInterrupt BPPROC IM:WORD
	LOCAL cw:WORD
	fnstcw cw
	and cw, 1111111111100000b
	mov ax, IM
	not ax
	and ax, 0000000000011111b
	or cw, ax
	fldcw cw
	ret
fpuSetInterrupt ENDP

;   Set the FPU precision mode (from FPU_PRECISION_*).
;   PC:WORD - the FPU precision mode.
fpuSetPrecision BPPROC PC:WORD
	LOCAL cw:WORD
	fnstcw cw
	and cw, 1111110011111111b
	mov ax, PC
	or cw, ax
	fldcw cw
	ret
fpuSetPrecision ENDP

;   Set the FPU rounding mode (from FPU_ROUND_*).
;   RC:WORD - the FPU rounding mode.
fpuSetRounding BPPROC RC:WORD
	LOCAL cw:WORD
	fnstcw cw
	and cw, 1111001111111111b
	mov ax, RC
	or cw, ax
	fldcw cw
	ret
fpuSetRounding ENDP

;   Return the absolute of Val in eax.
;   Val:SDWORD - value to get the absolute of.
intAbs BPPROC Val:SDWORD
	mov eax, Val
	cmp eax, 0
	jge intAbsNeg
		neg eax
	intAbsNeg:
	ret
intAbs ENDP

;   Clamp Val to range of [Min - Max] and return result in eax.
;   Val:SDWORD - value to clamp.
;   Min:SDWORD - minimum clamp range value.
;   Max:SDWORD - maximum clamp range value.
intClamp BPPROC Val:SDWORD, Min:SDWORD, Max:SDWORD
	mov eax, Val
	cmp eax, Min
	jge intClampSetMin
		mov eax, Min
	intClampSetMin:
	cmp eax, Max
	jle intClampSetMax
		mov eax, Max
	intClampSetMax:
	ret
intClamp ENDP

;   Calculate distance between From and To and return result in eax.
;   From:SDWORD - the first point, to calculate the distance from.
;   To:SDWORD - the second point, to calculate the distance to.
intDistance BPPROC From:SDWORD, To:SDWORD
	mov eax, From
	sub eax, To
	invoke intAbs, eax
	ret
intDistance ENDP

;   Check if Val is in the range of [Min - Max] and return result in pax (TRUE /
; FALSE).
;   Val:SDWORD - value to check.
;   Min:SDWORD - minimum range value.
;   Max:SDWORD - maximum range value.
intInRange BPPROC Val:SDWORD, Min:SDWORD, Max:SDWORD
	mov eax, Val
	cmp eax, Min
	jl intInRangeFalse
	cmp eax, Max
	jg intInRangeFalse
	mov pax, TRUE
	ret
	intInRangeFalse:
	mov pax, FALSE
	ret
intInRange ENDP

;   Returns a random SDWORD in range [Min - Max) in eax.
;   Min:SDWORD - minimum random range value.
;   Max:SDWORD - maximum random range value.
intRandRange BPPROC Min:SDWORD, Max:SDWORD
	mov eax, Max
	sub eax, Min
	invoke nRand, eax
	add eax, Min
	ret
intRandRange ENDP

;   Return the sign (-1 | 0 | 1) of Val in eax.
;   Val:SDWORD - value to get the sign of.
intSign BPPROC Val:SDWORD
	mov eax, Val
	cmp eax, 0
	jl intSignG
		mov eax, 1
		ret
	intSignG:
	jg intSignS
		mov eax, -1
		ret
	intSignS:
	xor eax, eax
	ret
intSign ENDP

;   Returns a random number in the range of [0 - Base). Uses nRandSeed value as
; seed.
;   Base:DWORD - random algorithm base, the maximum exclusive range.
nRand BPPROC Base:DWORD
	invoke nRandLocal, Base, OFFSET nRandSeed
	ret
nRand ENDP

;   Returns a random number in the range of [0 - Base). Uses Seed as a pointer
; to the seed value.
;   Base:DWORD - random algorithm base, the maximum exclusive range.
;   Seed:BPPtr - pointer to seed value (32-bit) to use and set.
nRandLocal BPPROC Base:DWORD, Seed:BPPtr
	IFDEF BP_RAND_PARKMILLER
	;   MASM32 Park Miller random number algorithm implementation, written by
	; Jaymeson Trudgen (NaN), optimized by Rickey Bowers Jr. (bitRAKE). 
	mov pax, Seed
	mov eax, DWORD PTR [pax]

	test eax, 80000000h
	jz @F
	add eax, 7FFFFFFFh

	@@:   
	xor edx, edx
	mov ecx, 127773
	div ecx
	mov ecx, eax
	mov eax, 16807
	mul edx
	mov edx, ecx
	mov ecx, eax
	mov eax, 2836
	mul edx
	sub ecx, eax
	mov eax, ecx
	mov pdx, Seed
	mov DWORD PTR [pdx], ecx
	xor edx, edx
	div Base

	mov eax, edx
	
	ELSEIFDEF BP_RAND_XOROSHIRO32
	; this implementation fucking sucks
	mov pdx, Seed
	movzx pax, WORD PTR [pdx]
	movzx pdx, WORD PTR [pdx+2]

	xor pdx, pax
	mov pcx, pax
	shr pcx, 32-12
	shl pax, 12
	or pax, pcx
	xor pax, pdx
	mov pcx, pdx
	shl pcx, 8
	xor pax, pcx
	; s0

	mov pcx, pdx
	shr pcx, 32-19
	shl pdx, 19
	or pdx, pcx
	; s1
	
	mov pcx, pdx
	shl ecx, 16
	or ecx, eax
	
	add pax, pdx
	mov pdx, Seed
	mov DWORD PTR [pdx], pcx
	xor pdx, pdx
	div Base
	mov pax, pdx
	ELSE
	; Mulberry32-based bijective hash of a Weyl counter
	mov pcx, Seed
	add DWORD PTR [pcx], 6D2B79F5h
	mov eax, DWORD PTR [pcx]
	shr eax, 15
	xor eax, DWORD PTR [pcx]
	mov ecx, 551353C9h
	mul ecx
	mov ecx, eax
	shr eax, 13
	xor eax, ecx
	mov ecx, 32CCD373h
	mul ecx
	mov ecx, eax
	shr eax, 16
	xor eax, ecx
	xor edx, edx
	div Base
	mov eax, edx
	
	ENDIF
	ret
nRandLocal ENDP

;   Randomize the nRandSeed for nRand (set nRandSeed to current tick count).
nRandomize BPPROC
	IFDEF GetTickCount
		call GetTickCount
	ELSEIF (@Cpu and (BP_CPU_586 or BP_CPU_686))	; >= .586
		rdtsc
	ENDIF
	mov nRandSeed, eax
	ret
nRandomize ENDP

ELSE
	ECHO BP3D: Duplicate include file BP3DMaths.inc
ENDIF
