;
;   BP3DArrays.inc
;   Version 0.8ac1
;   BP3D array helper functions extension.
;   Is available for independent importing without main BP3D.
;
;   Copyright (c) 2025-2026 Yevhenii Ionenko (aka GreatCorn).
;   All rights reserved.
;   Licensed under the terms of the MIT license (see ..\LICENSE.txt).
;

IFNDEF BP3D_ARRAYS_INC
BP3D_ARRAYS_INC EQU <1>

IFNDEF BP3D_TYPEDEF_INC
	include BP3DTypedef.inc
ENDIF

; ----- INTERFACE -----
.DATA
IFDEF BP_ARRAY_USE_ORDER
;   Array structuring orders, from most to least significant axes. Generally, 
; most significant axes get iterated first, inside their iterations are then the
; lesser-significance axes. X may represent rows, Y columns and Z depth. The
; axes defined here represent the default order of processing when 
; BP_ARRAY_USE_ORDER isn't defined.
bp2DArrayOrder	DB "YX"		; Order of 2D arrays
bp3DArrayOrder	DB "ZYX"	; Order of 3D arrays
ENDIF

; ----- IMPLEMENTATION -----
.CODE

;   Create 1D array of length ArrayLength, for elements of size DataSize and 
; return the pointer in pax and resulting size in pcx.
;   DataSize:BPPtr - SIZEOF the data type in the array.
;   ArrayLength:BPPtr - length of the array to create.
bp1DArrayCreate BPPROC DataSize:BPPtr, ArrayLength:BPPtr
	mov pax, ArrayLength
	.IF (DataSize > 1)
		mul DataSize
	.ENDIF
	push pax
	invoke bpMalloc, bpDefHeap, HEAP_ZERO_MEMORY, pax
	pop pcx
	ret
bp1DArrayCreate ENDP

;   Calculate the offset (index * DataSize) in 1D array by position X and return
; it in pax.
;   X:BPPtr - position in 1D array.
;   DataSize:BPPtr - SIZEOF the data type in the array.
bp1DArrayGetOffset BPPROC X:BPPtr, DataSize:BPPtr
	mov pax, X
	mul DataSize
	ret
bp1DArrayGetOffset ENDP

;   Calculate the position in 1D array by offset (index * DataSize) and return
; it in pax.
;   ArrayOffset:BPPtr - the array data block offset to calculate position from.
;   DataSize:BPPtr - SIZEOF the data type in the array.
bp1DArrayGetPosition BPPROC ArrayOffset:BPPtr, DataSize:BPPtr
	mov pax, ArrayOffset
	xor pdx, pdx
	div DataSize
	ret
bp1DArrayGetPosition ENDP

;   Create 2D array of dimensions ArrayWidth x ArrayHeight, for elements of size
; DataSize, return the pointer in pax and resulting size in pcx.
;   DataSize:BPPtr - SIZEOF the data type in the array.
;   ArrayWidth:BPPtr - width of the array to create.
;   ArrayHeight:BPPtr - height of the array to create.
bp2DArrayCreate BPPROC DataSize:BPPtr, ArrayWidth:BPPtr, ArrayHeight:BPPtr
	mov pax, ArrayWidth
	mul ArrayHeight
	.IF (DataSize > 1)
		mul DataSize
	.ENDIF
	push pax
	invoke bpMalloc, bpDefHeap, HEAP_ZERO_MEMORY, pax
	pop pcx
	ret
bp2DArrayCreate ENDP

;   Calculate the offset (index * DataSize) in 2D array by position [X, Y] and
; return it in pax.
;   X:BPPtr - X position in 2D array.
;   Y:BPPtr - Y position in 2D array.
;   ArrayWidth:BPPtr - the width of the array to calculate offset.
;   DataSize:BPPtr - SIZEOF the data type in the array.
bp2DArrayGetOffset BPPROC X:BPPtr, Y:BPPtr, ArrayWidth:BPPtr, \
DataSize:BPPtr
	IFDEF BP_ARRAY_USE_ORDER
	.IF (bp2DArrayOrder[0] == 'Y')
	ENDIF
		mov pax, Y
		mul ArrayWidth
		add pax, X
	IFDEF BP_ARRAY_USE_ORDER
	.ELSE
		mov pax, X
		mul ArrayWidth
		add pax, Y
	.ENDIF
	ENDIF
	.IF (DataSize > 1)
		mul DataSize
	.ENDIF
	ret
bp2DArrayGetOffset ENDP

;   Calculate the position (by bp2DArrayOrder) in 2D array by offset (index * 
; DataSize) and return it as [pdx, pax].
;   ArrayOffset:BPPtr - the array data block offset to calculate position from.
;   ArrayWidth:BPPtr - the width of the array to calculate position.
;   DataSize:BPPtr - SIZEOF the data type in the array.
bp2DArrayGetPosition BPPROC ArrayOffset:BPPtr, ArrayWidth:BPPtr, \
DataSize:BPPtr
	mov pax, ArrayOffset
	xor pdx, pdx
	.IF (DataSize > 1)
		div DataSize
	.ENDIF
	;xor pdx, pdx	; ArrayOffset should be a multiple of DataSize
	div ArrayWidth
	IFDEF BP_ARRAY_USE_ORDER
	.IF (bp2DArrayOrder[0] == 'X')
		xchg pdx, pax
	.ENDIF
	ENDIF
	ret
bp2DArrayGetPosition ENDP

;   Create 3D array of dimensions ArrayWidth x ArrayHeight x ArrayDepth, for
; elements of size DataSize, return pointer in pax and resulting size in pcx.
;   DataSize:BPPtr - SIZEOF the data type in the array.
;   ArrayWidth:BPPtr - width of the array to create.
;   ArrayHeight:BPPtr - height of the array to create.
;   ArrayDepth:BPPtr - depth of the array to create.
bp3DArrayCreate BPPROC DataSize:BPPtr, ArrayWidth:BPPtr, \
ArrayHeight:BPPtr, ArrayDepth:BPPtr
	mov pax, ArrayWidth
	mul ArrayHeight
	mul ArrayDepth
	.IF (DataSize > 1)
		mul DataSize
	.ENDIF
	push pax
	invoke bpMalloc, bpDefHeap, HEAP_ZERO_MEMORY, pax
	pop pcx
	ret
bp3DArrayCreate ENDP

;   Calculate the offset (index * DataSize) in 3D array by position [X, Y, Z]
; and return it in pax.
;   X:BPPtr - X position in 3D array.
;   Y:BPPtr - Y position in 3D array.
;   Z:BPPtr - Z position in 3D array.
;   ArrayWidth:BPPtr - the width of the array to calculate offset.
;   ArrayHeight:BPPtr - the height of the array to calculate offset.
;   DataSize:BPPtr - SIZEOF the data type in the array.
bp3DArrayGetOffset BPPROC X:BPPtr, Y:BPPtr, Z:BPPtr, ArrayWidth:BPPtr, \
ArrayHeight:BPPtr, DataSize:BPPtr
	IFDEF BP_ARRAY_USE_ORDER
	.IF (bp3DArrayOrder[0] == 'Z')
	ENDIF
		mov pax, Z
	IFDEF BP_ARRAY_USE_ORDER
	.ELSEIF (bp3DArrayOrder[0] == 'Y')
		mov pax, Y
	.ELSE
		mov pax, X
	.ENDIF
	ENDIF
	mul ArrayHeight
	
	IFDEF BP_ARRAY_USE_ORDER
	.IF (bp3DArrayOrder[1] == 'Z')
	ENDIF
		add pax, Z
	IFDEF BP_ARRAY_USE_ORDER
	.ELSEIF (bp3DArrayOrder[1] == 'Y')
		add pax, Y
	.ELSE
		add pax, X
	.ENDIF
	ENDIF
	mul ArrayWidth
	
	IFDEF BP_ARRAY_USE_ORDER
	.IF (bp3DArrayOrder[2] == 'Z')
	ENDIF
		add pax, Z
	IFDEF BP_ARRAY_USE_ORDER
	.ELSEIF (bp3DArrayOrder[2] == 'Y')
		add pax, Y
	.ELSE
		add pax, X
	.ENDIF
	ENDIF
	
	.IF (DataSize > 1)
		mul DataSize
	.ENDIF
	ret
bp3DArrayGetOffset ENDP

;   Calculate the position (by bp3DArrayOrder) in 3D array by offset (index * 
; DataSize) and return it as [pdx, pax, pcx].
;   ArrayOffset:BPPtr - the array data block offset to calculate position from.
;   ArrayWidth:BPPtr - the width of the array to calculate position.
;   ArrayHeight:BPPtr - the height of the array to calculate position.
;   DataSize:BPPtr - SIZEOF the data type in the array.
bp3DArrayGetPosition BPPROC ArrayOffset:BPPtr, ArrayWidth:BPPtr, \
ArrayHeight:BPPtr, DataSize:BPPtr
	mov pax, ArrayOffset
	xor pdx, pdx
	.IF (DataSize > 1)
		div DataSize
	.ENDIF
	
	push pax		; Offset (/datasize)
	mov pax, ArrayWidth
	mul ArrayHeight
	mov pcx, pax
	pop pax
	div pcx			; Z in pax, X*Y in pdx
	mov pcx, pax	; Z in pcx
	mov pax, pdx
	xor pdx, pdx
	div ArrayWidth	; Y in pax, X in pdx
	
	IFDEF BP_ARRAY_USE_ORDER
		; Surely there has to be a more graceful way of doing this
		mov ArrayWidth, pdx		; X
		mov ArrayHeight, pax	; Y
		mov DataSize, pcx		; Z
		.IF (bp3DArrayOrder[0] == 'Y')
			mov pcx, ArrayHeight
		.ELSEIF (bp3DArrayOrder[0] == 'X')
			mov pcx, ArrayWidth
		.ENDIF
		.IF (bp3DArrayOrder[1] == 'Z')
			mov pax, DataSize
		.ELSEIF (bp3DArrayOrder[1] == 'X')
			mov pax, ArrayWidth
		.ENDIF
		.IF (bp3DArrayOrder[2] == 'Z')
			mov pdx, DataSize
		.ELSEIF (bp3DArrayOrder[2] == 'Y')
			mov pdx, ArrayHeight
		.ENDIF
	ENDIF
	ret
bp3DArrayGetPosition ENDP

;   Append data to end of an array and return new reallocated array pointer in 
; pax (mov pax to ArrayPtr after calling).
;   ArrayPtr:BPPtr - pointer to (the first element of) the array.
;   DataPtr:BPPtr - pointer to the data to be appended.
;   DataSize:BPPtr - SIZEOF the data at DataPtr.
bpArrayAppend BPPROC ArrayPtr:BPPtr, DataPtr:BPPtr, DataSize:BPPtr
	LOCAL retVal:BPPtr
	.IF (ArrayPtr)
		invoke HeapSize, bpDefHeap, 0, ArrayPtr
		push pax
		add pax, DataSize
		invoke bpReAlloc, bpDefHeap, 0, ArrayPtr, pax
		mov retVal, pax
		pop pax
		add pax, retVal
	.ELSE
		invoke bpMalloc, bpDefHeap, 0, DataSize
		mov retVal, pax
	.ENDIF
	invoke RtlMoveMemory, pax, DataPtr, DataSize
	mov pax, retVal
	ret
bpArrayAppend ENDP

;   Remove data at DataOffset position in array, move the data accordingly and
; return new reallocated array pointer in pax.
;   ArrayPtr:BPPtr - pointer to (the first element of) the array.
;   DataOffset:BPPtr - offset (in bytes) of the data in array.
;   DataSize:BPPtr - SIZEOF the data to remove.
bpArrayRemove BPPROC ArrayPtr:BPPtr, DataOffset:BPPtr, DataSize:BPPtr
	invoke HeapSize, bpDefHeap, 0, ArrayPtr
	mov pcx, ArrayPtr
	add pcx, DataOffset
	mov pdx, pcx
	add pdx, DataSize
	sub pax, DataSize
	push pax
	sub pax, DataOffset
	invoke RtlMoveMemory, pcx, pdx, pax
	pop pax
	invoke bpReAlloc, bpDefHeap, 0, ArrayPtr, pax
	ret
bpArrayRemove ENDP

ELSE
	ECHO BP3D: Duplicate include file BP3DArrays.inc
ENDIF
