;
;   BP3DAssets.inc
;   Version 0.5ac1
;   BP3D raw asset format importers (animations, GL lists, dynamic meshes, 
; textures) extension.
;   May be considered deprecated or moved to a separate project as it exists
; almost solely for demos and personal projects and uses its own asset types.
;
;   Copyright (c) 2025-2026 Yevhenii Ionenko (aka GreatCorn).
;   All rights reserved.
;   Licensed under the terms of the MIT license (see ..\LICENSE.txt).
;


IFNDEF BP3D_ASSETS_INC
BP3D_ASSETS_INC EQU <1>

IFNDEF BP_GLU
BP_GLU EQU <1>
IFDEF BP_WININC
	include include\gl\glu.inc
	includelib glu32.lib
ELSEIFNDEF BP_CUSTOM_INCLUDES
	include include\glu32.inc
	includelib glu32.lib
ENDIF
ENDIF

IFDEF rax
	ECHO BP3D: WARNING! BP3DAssets.inc GLU calls are invalid and untested on x64.
ENDIF

; ----- INTERFACE -----

; ----- TYPES -----

BPMesh STRUCT		; Compound mesh structure (arrays of vertices, UVs, normals)
	Count		DWORD 0	; How many vertex objects are there
	Vertices	BPPtr 0	; Pointer to a Vector3[Count] array of mesh vertices
	TexCoords	BPPtr 0	; Pointer to a Vector2[Count] array of mesh UVs
	Normals		BPPtr 0	; Pointer to a Vector3[Count] array of mesh normals
	V2Size		BPPtr 0	; The size, in bytes, of the TexCoords array
	V3Size		BPPtr 0	; The size, in bytes, of the Vertices and Normals arrays
BPMesh ENDS

BPAnimTrack STRUCT
	ByteSize	DWORD 0		; The size, in bytes, of Frames
	Frames		BPPtr ?		; Pointer to an array of abstract frames
	Looping		BPBool FALSE; If the animation restarts when its end is reached
BPAnimTrack ENDS

;   Every BPAnimFrame type has a Time DWORD at the start, which contains the
; frame number.

;   (Position:Vector3, Rotation:Vector3, Scale:Vector3)
BPAnimFramePRS STRUCT
	Time		DWORD ?
	Position	Vector3 <?, ?, ?>
	Rotation	Vector3 <?, ?, ?>
	Scale		Vector3 <?, ?, ?>
BPAnimFramePRS ENDS

;   (Matrix[16]:REAL4)
BPAnimFrameMatrix STRUCT
	Time		DWORD ?
	Matrix		REAL4 16 DUP(?)
BPAnimFrameMatrix ENDS

;   (Vertex[Mesh.Count]:Vector3, <Normals[Mesh.Count]:Vector3>)
BPAnimFrameVertex STRUCT
	Time		DWORD ?
;	Vertex		Vector3 Mesh.Count DUP (<?, ?, ?>)
;	IF MeshUseNormals
;		Normals		Vector3 Mesh.Count DUP (<?, ?, ?>)
;	ENDIF
BPAnimFrameVertex ENDS

;   Animation player
BPAnimPlayer STRUCT
	TrackPtr	BPPtr 0		; Pointer to a BPAnimTrack (sets to 0 if none)
	FrameOffset	BPPtr 0		; Relative ptr offset from TrackPtr to current frame
	
	Timer		REAL4 0.0	; The timer that updates FrameOffset
	Speed		REAL4 1.0	; Playback speed (1.0 = 100%)
	
	Interpolation	BPEnum BP_INTERPOLATE_LINEAR	; Frame interpolation type
	
	BPTInterpolProc TYPEDEF PROTO :BPPtr, :REAL4, :BPPtr, :BPPtr, :BPPtr, :BPPtr
	BPPInterpolProc TYPEDEF PTR BPTInterpolProc
	InterpolProc	BPPInterpolProc 0
	
	FrameType	BPEnum BPA_FRAME_PRS	; Frame data type
	FrameSize	BPPtr 0					; Size of individual frame (calculated)
	
	; Animation properties binds
	UNION
		; Case FrameType of BPA_FRAME_PRS (12 - union size)
		STRUCT
			Position	BPPtr 0		; Pointer to :Vector3
			Rotation	BPPtr 0		; Pointer to :Vector3 (Euler)
			Scale 		BPPtr 0		; Pointer to :Vector3
		ENDS
	
		; Case FrameType of BPA_FRAME_MATRIX (4)
		STRUCT
			Matrix		BPPtr 0		; Pointer to :REAL4[16]
		ENDS
	
		; Case FrameType of BPA_FRAME_VERTEX (5)
		STRUCT
			Mesh			BPPtr 0		; Pointer to BPMesh
			MeshUseNormals	BPBool 0	; If normals are included in frame data
		ENDS
	ENDS
BPAnimPlayer ENDS


; ----- CONSTANTS -----
;   BP animation interpolation types
;   No interpolation (doesn't copy vertex data and simply changes the BPMesh 
; pointer value if BPAnimPlayer.FrameType is BPA_FRAME_VERTEX and
; BP_INTERPOLATION_DYNAMIC is not defined).
BP_INTERPOLATE_CONSTANT	EQU 0
;   True linear interpolation. Sets value to interpolated between previous and
; next frame.
BP_INTERPOLATE_LINEAR	EQU 1
;   Speed-based linear interpolation. Was supposed to calculate amount to move
; from previous frame value to next frame value in set amount of time, but that
; would introduce drift, so in reality it calculates from current value and the
; result is logarithmic interpolation. Allows smoothing between animations.
BP_INTERPOLATE_LINEAR_S	EQU 2
;   
BP_INTERPOLATE_CUSTOM	EQU 3

; BP animation frame data types
BPA_FRAME_PRS		EQU 0	; BPAnimFramePRS
BPA_FRAME_MATRIX	EQU 1	; BPAnimFrameMatrix
BPA_FRAME_VERTEX	EQU 2	; BPAnimFrameVertex

BPT_HEADER EQU 9	; BP texture header size, in bytes

; BP texture color and data formats
BPT_RGB8	EQU 0	; (R8, G8, B8)		24-bit
BPT_RGBA8	EQU 1	; (R8, G8, B8, A8)	32-bit
BPT_RGB565	EQU 2	; (R5, G6, B5)		16-bit
BPT_RGB5A1	EQU 3	; (R5, G5, B5, A1)	16-bit
BPT_RGBA4	EQU 4	; (R4, G4, B4, A4)	16-bit
BPT_RGB332	EQU 5	; (R3, G3, B2)		8-bit
BPT_L8		EQU 6	; (L8)				8-bit (monochrome, luminance)

.CONST
bpAssetNotFoundStr		DB " not found!", 0

; ----- DATA FIELDS -----
.DATA
bpAnimationFPS			REAL4 30.0		; Exported FPS for speed calculation
bpAnimInterpolateSpeed	REAL4 1.0		; Linear interpolation factor
bpErrorNotFound			BPBool FALSE	; Error out on file not found
bpNormalsColor			REAL4 1.0, 0.0, 0.0, 0.5	; bpDrawNormals color
bpTextureClamp			BPBool FALSE	; Enable texture wrap clamp on import
bpTextureFiltering		BPBool FALSE	; Enable texture filtering on import
bpTextureMipmaps		BPBool FALSE	; Enable mipmap generation and usage

; ----- IMPLEMENTATION -----
.CODE
bpLoadFile PROTO :BPPtr, :BPPtr
bpTexImage2D PROTO :DWORD, :DWORD, :BYTE, :BPPtr

;   Simple boilerplate action code that calls bpErrorInvalidFile when 
; (pax == INVALID_HANDLE_VALUE).
bpCheckFileInvalid MACRO
	.IF (pax == INVALID_HANDLE_VALUE)
		invoke bpErrorInvalidFile, FilePath
		xor pax, pax
		ret
	.ENDIF
ENDM

;   Simple MASM SADD replacement. Declares a string and returns its ADDR in pax.
;   qStr:String - quoted string.
s MACRO qStr:REQ
	LOCAL strDb
	.DATA
		strDb DB qStr,0
	.CODE
	EXITM <ADDR strDb>
ENDM

;   Load abstract animation track data that can be interpreted by a BPAnimPlayer
; based on BPAnimPlayer.FrameType.
;   BPAnimPtr:BPPtr - pointer to a BPAnimTrack structure.
;   FilePath:String - quoted file path string.
LoadBPA MACRO BPAnimPtr:REQ, FilePath:REQ
	invoke bpLoadBPA, BPAnimPtr, s(FilePath)
ENDM

;   Load a file storing interleaved sequences of UV (x, y), normal (x, y, z) and
; vertex (x, y, z) REAL4 values as a GL list. Rendered using glCallList.
;   GLListPtr:BPPtr - pointer to an uninitialized OpenGL list.
;   FilePath:String - quoted file path string.
LoadBPL MACRO GLListPtr:REQ, FilePath:REQ
	invoke bpLoadBPL, GLListPtr, s(FilePath)
ENDM

;   Load a file storing sequences of vertex (x, y, z), UV (x, y), and normal
; (x, y, z) REAL4 values as a BPMesh struct. Rendered using bpDrawMesh 
; (subsequent glDrawArrays calls).
;   BPMeshPtr:BPPtr - pointer to a BPMesh structure.
;   FilePath:String - quoted file path string.
LoadBPM MACRO BPMeshPtr:REQ, FilePath:REQ
	invoke bpLoadBPM, BPMeshPtr, s(FilePath)
ENDM

;   Load a BoilPlate texture - a raw image file with a BPT_HEADER-byte header
; which specifies its color format and dimensions.
;   GLTexPtr:BPPtr - pointer to an uninitialized OpenGL texture.
;   FilePath:String - quoted file path string.
LoadBPT MACRO GLTexPtr:REQ, FilePath:REQ
	invoke bpLoadBPT, GLTexPtr, s(FilePath)
ENDM

;   Load a file's entire contents and return the allocated buffer in pax. 
; Returns 0 if file is not found.
;   FilePath:String - quoted file path string.
LoadFile MACRO FilePath:REQ
	invoke bpLoadFile, s(FilePath), 0
ENDM

;   Unified vertex, texcoord and normal drawing procedure for BPMesh structure.
;   BPMeshPtr:BPPtr - pointer to a BPMesh structure.
bpDrawMesh BPPROC BPMeshPtr:BPPtr
	push pbx
	ASSUME pbx:PTR BPMesh
	mov pbx, BPMeshPtr
	
	invoke glVertexPointer, 3, GL_FLOAT, 0, [pbx].Vertices
	invoke glTexCoordPointer, 2, GL_FLOAT, 0, [pbx].TexCoords
	invoke glNormalPointer, GL_FLOAT, 0, [pbx].Normals
	invoke glDrawArrays, GL_TRIANGLES, 0, [pbx].Count
	
	;push BPMeshPtr
	;call bpDrawNormals
	
	ASSUME pbx:nothing
	pop pbx
	ret
bpDrawMesh ENDP

;   Debug utility to draw vertex normal vector lines of a mesh.
;   BPMeshPtr:BPPtr - pointer to a BPMesh structure.
bpDrawNormals BPPROC BPMeshPtr:BPPtr
	LOCAL col:Vector4, vertex:Vector3
	
	invoke glPushAttrib, GL_ENABLE_BIT
	invoke glGetFloatv, GL_CURRENT_COLOR, ADDR col
	
	invoke glColor4fv, ADDR bpNormalsColor
	invoke glDisable, GL_FOG
	invoke glDisable, GL_LIGHTING
	invoke glDisable, GL_TEXTURE_2D
	
	.IF (bpNormalsColor[12] != 1065353216)
		invoke glEnable, GL_BLEND
		invoke glBlendFunc, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA
	.ENDIF
	
	invoke glBegin, GL_LINES
	
	push pbx
	xor pbx, pbx
	ASSUME pdx:PTR BPMesh
	mov pdx, BPMeshPtr
	.WHILE (pbx < [pdx].V3Size)
		mov pax, pbx
		add pax, [pdx].Vertices
		invoke Vector3Copy, ADDR vertex, pax
		invoke glVertex3fv, ADDR vertex
		mov pax, pbx
		mov pdx, BPMeshPtr
		add pax, [pdx].Normals
		invoke Vector3Add, ADDR vertex, pax
		invoke glVertex3fv, ADDR vertex
		
		mov pdx, BPMeshPtr
		add pbx, SIZEOF Vector3
	.ENDW
	ASSUME pdx:nothing
	pop pbx
	invoke glEnd
	
	invoke glColor4fv, ADDR col
	call glPopAttrib
	
	ret
bpDrawNormals ENDP

;   Output error message that a certain file is not found via bpError.
;   FilePath:BPPtr - pointer to the file path string.
bpErrorInvalidFile BPPROC FilePath:BPPtr
	LOCAL strL:BPPtr, strPtr:BPPtr
	IFDEF BP_IMPORTERS_VERBOSE
	IFDEF print
		print "File "
		print FilePath
		print " not found!", 13, 10
	ENDIF
	ENDIF
	
	.IF (bpErrorNotFound)
		mov pax, FilePath
		.WHILE (BYTE PTR [pax])
			inc pax
		.ENDW
		sub pax, FilePath
		mov strL, pax
		add pax, SIZEOF bpAssetNotFoundStr
		mov strPtr, bpR(bpMalloc, bpDefHeap, 0, pax)
		invoke RtlMoveMemory, strPtr, FilePath, strL
		mov pax, strPtr
		add pax, strL
		invoke RtlMoveMemory, pax, ADDR bpAssetNotFoundStr, \
		SIZEOF bpAssetNotFoundStr
		
		invoke bpError, strPtr, 0
		invoke bpFree, bpDefHeap, 0, strPtr
	.ENDIF
	ret
bpErrorInvalidFile ENDP

;   Free BPAnimTrack data.
;   BPAnimPtr:BPPtr - pointer to a BPAnimTrack structure.
bpFreeBPA BPPROC BPAnimPtr:BPPtr
	ASSUME pax:PTR BPAnimTrack
	
	mov pax, BPAnimPtr
	invoke bpFree, bpDefHeap, 0, [pax].Frames
	
	ASSUME pax:nothing
	ret
bpFreeBPA ENDP

;   Free BPMesh data.
;   BPMeshPtr:BPPtr - pointer to a BPMesh structure.
bpFreeBPM BPPROC BPMeshPtr:BPPtr
	push pbx
	ASSUME pbx:PTR BPMesh
	mov pbx, BPMeshPtr
	
	invoke bpFree, bpDefHeap, 0, [pbx].Vertices
	invoke bpFree, bpDefHeap, 0, [pbx].TexCoords
	invoke bpFree, bpDefHeap, 0, [pbx].Normals
	ASSUME pbx:nothing
	pop pbx
	ret
bpFreeBPM ENDP

;   Loader functions repeat their macro counterparts, except that the FilePath
; is a pointer to the file path string.
bpLoadBPA BPPROC BPAnimPtr:BPPtr, FilePath:BPPtr
	LOCAL hFile:HANDLE, dwHighSize:DWORD, dwFileSize:DWORD, dwArraySize:DWORD
	LOCAL dwBytesRead:DWORD
	ASSUME pcx:PTR BPAnimTrack
	
	invoke CreateFile, FilePath, GENERIC_READ, FILE_SHARE_READ, 0, \
	OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0
    mov hFile, pax
	
	bpCheckFileInvalid

    invoke GetFileSize, hFile, ADDR dwHighSize
    mov dwFileSize, eax
	invoke bpMalloc, bpDefHeap, 0, dwFileSize
	mov pcx, BPAnimPtr
	mov [pcx].Frames, pax
	bpMEM32 [pcx].ByteSize, dwFileSize
	
	push pbx
	mov pbx, [pcx].Frames
	invoke ReadFile, hFile, pbx, dwFileSize, ADDR dwBytesRead, 0
	pop pbx
	
	IFDEF BP_IMPORTERS_VERBOSE
	IFDEF print
		push pax
		print FilePath, 9
		print "ReadFile value:", 32
		pop pax
		push pax
		print str$(eax), 9
		pop pax
		push pax
		print "bytes read:", 32
		print str$(dwBytesRead), 9
		print "file size:", 32
		print str$(dwFileSize), 13, 10
		pop pax
	ENDIF
	ENDIF
	
    invoke CloseHandle, hFile
	
	ASSUME pcx:nothing
	ret
bpLoadBPA ENDP

bpLoadBPL BPPROC GLListPTR:BPPtr, FilePath:BPPtr
	LOCAL buffer:BPPtr, listIndex:DWORD, dwFileSize:DWORD
	
	invoke bpLoadFile, FilePath, ADDR dwFileSize
	mov buffer, pax
	
	invoke glGenLists, 1
	mov listIndex, eax
	invoke glNewList, listIndex, GL_COMPILE
	invoke glBegin, GL_TRIANGLES
	
	push pbx	; Preserve pbx
	xor pbx, pbx
	.WHILE (ebx < dwFileSize)
		add pbx, buffer
		
		; Get the UV data
		invoke glTexCoord2fv, pbx
		add pbx, 8
		
		; Get the normals
		invoke glNormal3fv, pbx
		add pbx, 12
		
		; Get the vertices
		invoke glVertex3fv, pbx
		add pbx, 12
		
		sub pbx, buffer
	.ENDW
	pop pbx
	
	invoke glEnd
	invoke glEndList
	
    invoke bpFree, bpDefHeap, 0, buffer
	
	mov pax, GLListPTR
	mov ecx, listIndex
	mov DWORD PTR [pax], ecx
	ret
bpLoadBPL ENDP

bpLoadBPM BPPROC BPMeshPtr:BPPtr, FilePath:BPPtr
	LOCAL hFile:HANDLE, dwHighSize:DWORD, dwFileSize:DWORD, dwArraySize:DWORD
	LOCAL v3Size:DWORD, v2Size:DWORD, dwBytesRead:DWORD
	push pbx
	ASSUME pbx:PTR BPMesh
	mov pbx, BPMeshPtr
	
	invoke CreateFile, FilePath, GENERIC_READ, FILE_SHARE_READ, 0, \
	OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0
    mov hFile, pax
	
	bpCheckFileInvalid

    invoke GetFileSize, hFile, ADDR dwHighSize
    mov dwFileSize, eax
	
	mov eax, dwFileSize
	mov ecx, 8
	xor edx, edx
	div ecx
	mov dwArraySize, eax
	push pax
	
	mov ecx, 4
	div ecx
	mov [pbx].Count, eax
	
	pop pax
	mov ecx, 3				; Allocate the Vertices array
	mul ecx
	mov v3Size, eax
	invoke bpMalloc, bpDefHeap, 0, v3Size
	mov [pbx].Vertices, pax
	mov eax, v3Size
	mov [pbx].V3Size, pax
	
	mov eax, dwArraySize	; Allocate the TexCoords array
	mov ecx, 2
	mul ecx
	mov v2Size, eax
	invoke bpMalloc, bpDefHeap, 0, v2Size
	mov [pbx].TexCoords, pax
	mov eax, v2Size
	mov [pbx].V2Size, pax
	
	invoke bpMalloc, bpDefHeap, 0, v3Size	; Allocate the Normals array
	mov [pbx].Normals, pax
	
    invoke ReadFile, hFile, [pbx].Vertices, v3Size, ADDR dwBytesRead, 0
    invoke ReadFile, hFile, [pbx].TexCoords, v2Size, ADDR dwBytesRead, 0
    invoke ReadFile, hFile, [pbx].Normals, v3Size, ADDR dwBytesRead, 0	
	
	IFDEF BP_IMPORTERS_VERBOSE
	IFDEF print
		pushad
		print FilePath, 9
		print "ReadFile value:", 32
		popad
		pushad
		print str$(eax), 9
		popad
		print "bytes read:", 32
		print str$(dwBytesRead), 9
		print "file size:", 32
		print str$(dwFileSize), 13, 10
	ENDIF
	ENDIF
	
    invoke CloseHandle, hFile
	
	ASSUME pbx:nothing
	pop pbx
	ret
bpLoadBPM ENDP

bpLoadBPT BPPROC GLTexPtr:BPPtr, FilePath:BPPtr
	LOCAL buffer:BPPtr, texIndex:DWORD, texType:BYTE, texW:DWORD, texH:DWORD
	LOCAL texFormat:DWORD, texDataType:DWORD
	
	invoke bpLoadFile, FilePath, 0
	.IF (!pax)
		ret
	.ENDIF
	mov buffer, pax
	
	mov al, BYTE PTR [pax]
	mov texType, al
	
	add buffer, 1
	mov pax, buffer
	mov eax, DWORD PTR [pax]
	mov texW, eax
	
	add buffer, 4
	mov pax, buffer
	mov eax, DWORD PTR [pax]
	mov texH, eax
	
	add buffer, 4
	
	invoke glGenTextures, 1, ADDR texIndex
	invoke glBindTexture, GL_TEXTURE_2D, texIndex
	.IF (bpTextureFiltering)
		.IF (bpTextureMipmaps)
			mov eax, GL_LINEAR_MIPMAP_LINEAR
		.ELSE
			mov eax, GL_LINEAR
		.ENDIF
		invoke glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, eax
		invoke glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR
	.ELSE
		.IF (bpTextureMipmaps)
			mov eax, GL_NEAREST_MIPMAP_LINEAR
		.ELSE
			mov eax, GL_NEAREST
		.ENDIF
		invoke glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, eax
		invoke glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST
	.ENDIF
	
	.IF (bpTextureClamp)
		invoke glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP
		invoke glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP
	.ENDIF
	
	.IF (texType == BPT_RGB8)
		mov texFormat, GL_RGB
		mov texDataType, GL_UNSIGNED_BYTE
	.ELSEIF (texType == BPT_RGBA8)
		mov texFormat, GL_RGBA
		mov texDataType, GL_UNSIGNED_BYTE
	.ELSEIF (texType == BPT_RGB565)
		mov texFormat, GL_RGB
		mov texDataType, 8363h	; GL_UNSIGNED_SHORT_5_6_5
	.ELSEIF (texType == BPT_RGB5A1)
		mov texFormat, GL_RGBA
		mov texDataType, 8034h	; GL_UNSIGNED_SHORT_5_5_5_1
	.ELSEIF (texType == BPT_RGBA4)
		mov texFormat, GL_RGBA
		mov texDataType, 8033h	; GL_UNSIGNED_SHORT_4_4_4_4
	.ELSEIF (texType == BPT_RGB332)
		mov texFormat, GL_RGB
		mov texDataType, 8032h	; GL_UNSIGNED_BYTE_3_3_2
	.ELSEIF (texType == BPT_L8)
		mov texFormat, GL_LUMINANCE
		mov texDataType, GL_UNSIGNED_BYTE
	.ENDIF
	
	;   On some devices the OpenGL implementation behaves weirdly with mipmaps
	; and tries to build its own, even when it's not specified in code. This may
	; result in a lot of lag whenever there are many instances of a texture 
	; being used. On other devices, however, gluBuild#DMipmaps may not recognize
	; the extended texture color formats and will result in a GLU_INVALID_ENUM
	; error. On some older ones, neither gluBuild#DMipmaps or glTexImage2D will
	; be able to use the formats, so manual parsing must be done instead.
	;   If mipmaps are enabled via bpTextureMipmaps and gluBuild2DMipmaps fails 
	; with one of the extended texture color formats, then the decision to
	; try again with manual parsing is done to preserve the mipmaps. If they are
	; disabled, glTexImage2D is preferred instead.
	IFDEF BP_FORCE_MANUAL_TEXTURE
		invoke bpTexImage2D, texW, texH, texType, buffer
	ELSE
		.IF (texFormat == GL_RGBA)
			mov eax, 4
		.ELSEIF (texFormat == GL_LUMINANCE)
			mov eax, 1
		.ELSE
			mov eax, 3
		.ENDIF
		
		; Fuck you x64
		.IF (bpTextureMipmaps)
			invoke gluBuild2DMipmaps, GL_TEXTURE_2D, eax, texW, texH, \
			texFormat, texDataType, buffer
			
			push pax
			call glGetError
			pop pcx
		.ENDIF
		.IF (eax || ecx)
			.IF (bpTextureMipmaps)
				; Failed to generate mipmaps, do manual parsing
				invoke bpTexImage2D, texW, texH, texType, buffer
			.ELSE
				invoke glTexImage2D, GL_TEXTURE_2D, 0, texFormat, texW, texH, \
				0, texFormat, texDataType, buffer
				call glGetError
				
				.IF (eax)
					invoke bpTexImage2D, texW, texH, texType, buffer
				.ENDIF
			.ENDIF
		.ENDIF
	ENDIF
	
	sub buffer, 9
    invoke bpFree, bpDefHeap, 0, buffer
	
	mov pax, GLTexPtr
	mov ecx, texIndex
	mov DWORD PTR [pax], ecx
	ret
bpLoadBPT ENDP

;   Load binary file into a buffer and return it in eax.
;   FilePath:BPPtr - pointer to the file path string.
;   FileSizePtr:BPPtr - optional out pointer to DWORD to contain file size.
bpLoadFile BPPROC FilePath:BPPtr, FileSizePtr:BPPtr
	LOCAL hFile:HANDLE, dwFileSize:DWORD, dwBytesRead:DWORD, dwHighSize:DWORD
	LOCAL buffer:BPPtr
	
	invoke CreateFile, FilePath, GENERIC_READ, FILE_SHARE_READ, 0, \
	OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0
    mov hFile, pax
	
	bpCheckFileInvalid

    invoke GetFileSize, hFile, ADDR dwHighSize
    mov dwFileSize, eax
	.IF (FileSizePtr)
		mov pcx, FileSizePtr
		mov DWORD PTR [pcx], eax
	.ENDIF
	invoke bpMalloc, bpDefHeap, 0, dwFileSize
	mov buffer, pax

    invoke ReadFile, hFile, buffer, dwFileSize, ADDR dwBytesRead, 0
	
	IFDEF BP_IMPORTERS_VERBOSE
	IFDEF print
		pushad
		print FilePath, 9
		print "ReadFile value:", 32
		popad
		pushad
		print str$(eax), 9
		popad
		print "bytes read:", 32
		print str$(dwBytesRead), 9
		print "file size:", 32
		print str$(dwFileSize), 13, 10
	ENDIF
	ENDIF
	
    invoke CloseHandle, hFile
	
	mov pax, buffer
	ret
bpLoadFile ENDP

;   Save buffer to binary file.
;   FilePath:BPPtr - pointer to the file path string.
;   Buffer:BPPtr - pointer to the beginning of the data.
;   BufferSize:BPPtr - size of the data at Buffer.
bpSaveFile BPPROC FilePath:BPPtr, Buffer:BPPtr, BufferSize:BPPtr
	LOCAL hFile:HANDLE
	
	invoke CreateFile, FilePath, GENERIC_WRITE, FILE_SHARE_WRITE, 0, \
	CREATE_ALWAYS, FILE_FLAG_SEQUENTIAL_SCAN, 0
	mov hFile, pax
	
	invoke WriteFile, hFile, Buffer, BufferSize, 0, 0
	
	invoke CloseHandle, hFile
	ret
bpSaveFile ENDP

;   Specify an OpenGL texture from raw color buffer (converting to RGB(A)8 if
; the color format is not universally supported).
;   TextureWidth:DWORD - width of the specified texture.
;   TextureHeight:DWORD - height of the specified texture.
;   TextureType:BPEnum - a BPT_* value, specifying how color is stored.
;   Buffer:BPPtr - pointer to the beginning of the data.
bpTexImage2D BPPROC TextureWidth:DWORD, TextureHeight:DWORD, \
TextureType:BPEnum, Buffer:BPPtr
	LOCAL area:BPPtr, parsed:BPPtr, parsedSize:BPPtr
	LOCAL col[4]:BYTE, hasAlpha:BPBool
	
	; Guaranteed types
	.IF (TextureType == BPT_RGB8) || (TextureType == BPT_RGBA8)
		mov pax, Buffer
		mov parsed, pax
		.IF (TextureType == BPT_RGB8)
			mov hasAlpha, FALSE
		.ELSE
			mov hasAlpha, TRUE
		.ENDIF
		jmp bpTexImage2DBuild
	.ENDIF
	
	mov eax, TextureWidth
	mov ecx, TextureHeight
	mul ecx
	mov area, pax
	; Alpha handling
	.IF (TextureType == BPT_RGB5A1) || (TextureType == BPT_RGBA4)
		shl eax, 2	; * 4
		mov hasAlpha, TRUE
	.ELSE
		mov ecx, 3
		mul ecx
		mov hasAlpha, FALSE
	.ENDIF
	mov parsedSize, pax
	
	invoke bpMalloc, bpDefHeap, 0, parsedSize
	mov parsed, pax
	push pbx
	xor pbx, pbx
	.WHILE (pbx < area)
		mov pcx, pbx
		.IF (TextureType == BPT_RGB565) || (TextureType == BPT_RGB5A1) || \
		(TextureType == BPT_RGBA4)
			shl pcx, 1	; * 2
		.ENDIF
		add pcx, Buffer
		
		.IF (TextureType == BPT_RGB565)
			mov al, BYTE PTR [pcx+1]	; Red
			shr al, 3
			;and al, 00011111b
			shl al, 3	; * 8
			mov col[0], al
			
			mov ax, WORD PTR [pcx]	; Green
			shr ax, 5
			and al, 00111111b
			shl al, 2	; * 4
			mov col[1], al
			
			mov al, BYTE PTR [pcx]	; Blue
			and al, 00011111b
			shl al, 3	; * 8
			mov col[2], al
		.ELSEIF (TextureType == BPT_RGB5A1)
			mov al, BYTE PTR [pcx+1]	; Red
			shr al, 3
			;and al, 00011111b
			shl al, 3	; * 8
			mov col[0], al
			
			mov ax, WORD PTR [pcx]	; Green
			shr ax, 6
			and al, 00011111b
			shl al, 3	; * 4
			mov col[1], al
			
			mov al, BYTE PTR [pcx]	; Blue
			shr al, 1
			and al, 00011111b
			shl al, 3	; * 8
			mov col[2], al
			
			.IF (BYTE PTR [pcx] & 00000001b)	; Alpha
				mov col[3], 255
			.ELSE
				mov col[3], 0
			.ENDIF
		.ELSEIF (TextureType == BPT_RGBA4)
			mov al, BYTE PTR [pcx+1]	; Red
			shr al, 4
			;and al, 00001111b
			shl al, 4	; * 16
			mov col[0], al
			
			mov al, BYTE PTR [pcx+1]	; Green
			shl al, 4	; * 16
			mov col[1], al
			
			mov al, BYTE PTR [pcx]	; Blue
			shr al, 4
			;and al, 00001111b
			shl al, 4	; * 16
			mov col[2], al
			
			mov al, BYTE PTR [pcx]	; Alpha
			shl al, 4	; * 16
			mov col[3], al
		.ELSEIF (TextureType == BPT_RGB332)
			mov al, BYTE PTR [pcx]	; Red
			shr al, 5
			;and al, 00000111b
			shl al, 5	; * 32
			mov col[0], al
			
			mov al, BYTE PTR [pcx]	; Green
			shr al, 2
			and al, 00000111b
			shl al, 5	; * 32
			mov col[1], al
			
			mov al, BYTE PTR [pcx]	; Blue
			shl al, 6	; * 64
			mov col[2], al
		.ELSEIF (TextureType == BPT_L8)	; Should be available everywhere
			mov al, BYTE PTR [pcx]	; Gray
			mov col[0], al
			mov col[1], al
			mov col[2], al
		.ENDIF
		
		mov pax, pbx
		.IF (hasAlpha)
			shl eax, 2	; * 4
		.ELSE
			mov ecx, 3
			mul ecx
		.ENDIF
		add pax, parsed
		mov cx, WORD PTR col[0]
		mov BYTE PTR [pax], cl
		mov BYTE PTR [pax+1], ch
		mov cx, WORD PTR col[2]
		mov BYTE PTR [pax+2], cl
		.IF (hasAlpha)
			mov BYTE PTR [pax+3], ch
		.ENDIF
		
		inc pbx
	.ENDW
	pop pbx
	
	bpTexImage2DBuild:
	.IF (hasAlpha)
		mov eax, GL_RGBA
		mov edx, 4
	.ELSE
		mov eax, GL_RGB
		mov edx, 3
	.ENDIF
	
	.IF (bpTextureMipmaps)
		invoke gluBuild2DMipmaps, GL_TEXTURE_2D, edx, TextureWidth, \
		TextureHeight, eax, GL_UNSIGNED_BYTE, parsed
	.ELSE
		invoke glTexImage2D, GL_TEXTURE_2D, 0, edx, TextureWidth, \
		TextureHeight, 0, eax, GL_UNSIGNED_BYTE, parsed
	.ENDIF
	
	mov pax, Buffer
	.IF (parsed != pax)
		invoke bpFree, bpDefHeap, 0, parsed
	.ENDIF
	ret
bpTexImage2D ENDP

IFDEF BP3D_MATHS_INC
IFDEF BP3D_VECTORS_INC
;   This here below is legitimately the most horrid fucking animation system
; that I've ever had the displeasure of using. Nothing ever works first try and
; every single time it's a goddamn mess trying to distinguish which little bit
; of code you forgot to take into account that is causing the issue. If you've
; found yourself using or wanting to use this module and want to look into its
; animation system - don't. Save yourself a braincell and use a proper external
; library if only just for a single simple animation. This mess here is too deep
; in its own shit and doesn't deserve the time and effort to renovate it into
; something flexible and useful.

;   Start a BPAnimTrack from the beginning (or end, depending on 
; BPAnimPlayer.Speed).
;   BPAnimPlrPtr:BPPtr - pointer to a BPAnimPlayer structure.
;   BPAnimTrackPtr:BPPtr - pointer to a BPAnimTrack structure.
bpAnimPlay BPPROC BPAnimPlrPtr:BPPtr, BPAnimTrackPtr:BPPtr
	LOCAL frSize:BPPtr
	mov pax, BPAnimPlrPtr
	ASSUME pax:PTR BPAnimPlayer
	.IF ([pax].Speed & FLT_NEG)
		; Set FrameOffset to last frame OFFSET
		ASSUME pdx:PTR BPAnimTrack
		mov pdx, BPAnimTrackPtr
		; Get framesize
		mov pcx, [pax].Mesh
		ASSUME pcx:PTR BPMesh
		mov pcx, [pcx].V3Size	; Get vector3 array size (vert,norm)
		ASSUME pcx:nothing
		.IF ([pax].MeshUseNormals)
			add pcx, pcx
		.ENDIF
		mov frSize, pcx
		mov pcx, [pdx].ByteSize
		sub pcx, frSize
		sub pcx, 4
		mov pax, BPAnimPlrPtr
		mov [pax].FrameOffset, pcx
		add pcx, [pdx].Frames
		mov ecx, DWORD PTR [pcx]
		push pcx
		fild DWORD PTR [psp]
		fstp [pax].Timer
		add psp, SIZEOF BPPtr		
		ASSUME pdx:nothing
	.ELSE
		mov [pax].FrameOffset, 0
		mov [pax].Timer, 0
	.ENDIF
	bpMPM [pax].TrackPtr, BPAnimTrackPtr
	ASSUME pax:nothing
	ret
bpAnimPlay ENDP

;   Process a BPAnimPlayer - progress animation, interpolate values (if enabled)
; and loop or finish it upon reaching the end (or beginning, depending on
; BPAnimPlayer.Speed).
;   BPAnimPlrPtr:BPPtr - pointer to a BPAnimPlayer structure.
;   Delta:REAL4 - delta to apply to the animation and interpolation speed (as in
; deltaTime or deltaFixed etc).
bpProcessAnimPlayer BPPROC BPAnimPlrPtr:BPPtr, Delta:REAL4
	LOCAL floatVal:REAL4, animSpd:REAL4, fact:REAL4
	LOCAL frameAddr:BPPtr
	LOCAL timeOffset:BPPtr, intFrameSize:BPPtr, intStructSize:BPPtr
	LOCAL resFrame:BPPtr
	
	mov resFrame, FALSE
		
	push pbx	; We will be using pbx, so we'll pop it at the end
	
	ASSUME pcx:PTR BPAnimPlayer
	mov pcx, BPAnimPlrPtr
	.IF ([pcx].TrackPtr)
		; Calculate frame size
		.IF !([pcx].FrameSize)
			.IF ([pcx].FrameType == BPA_FRAME_PRS)
				mov [pcx].FrameSize, SIZEOF BPAnimFramePRS
			.ELSEIF ([pcx].FrameType == BPA_FRAME_MATRIX)
				mov [pcx].FrameSize, SIZEOF BPAnimFrameMatrix
			.ELSEIF ([pcx].FrameType == BPA_FRAME_VERTEX)
				mov pax, [pcx].Mesh
				ASSUME pax:PTR BPMesh
				mov eax, [pax].V3Size	; Get vector3 array size (vert/norm)
				.IF ([pcx].MeshUseNormals)
					shl eax, 1	; *2
				.ENDIF
				add eax, 4	; This is the time DWORD
				mov [pcx].FrameSize, pax
			.ENDIF
		.ENDIF
	
		ASSUME pdx:PTR BPAnimTrack
		
		; Get animation speed (Speed * FPS * Delta)
		fld [pcx].Speed
		fmul bpAnimationFPS
		fmul Delta
		fstp animSpd
		
		bpAnimate:
		
		fld [pcx].Timer
		fistp floatVal	; Round timer for comparing with frame numbers
		
		mov pdx, [pcx].TrackPtr		; Get the current track
		mov pax, [pdx].Frames		; Get the track's frames
		add pax, [pcx].FrameOffset	; Get current frame by offsetting
		mov frameAddr, pax
		
		mov eax, DWORD PTR [pax]	; Get current frame's time (first 4 bytes)
		.IF ([pcx].Speed & FLT_NEG)	; Negative speed
			.WHILE (SDWORD PTR floatVal <= eax); Progress frame (if needed)
				mov resFrame, TRUE
				.IF ([pcx].FrameType == BPA_FRAME_PRS)
					sub [pcx].FrameOffset, SIZEOF BPAnimFramePRS
					sub frameAddr, SIZEOF BPAnimFramePRS
				.ELSEIF ([pcx].FrameType == BPA_FRAME_MATRIX)
					sub [pcx].FrameOffset, SIZEOF BPAnimFrameMatrix
					sub frameAddr, SIZEOF BPAnimFrameMatrix
				.ELSEIF ([pcx].FrameType == BPA_FRAME_VERTEX)
					mov pax, [pcx].FrameSize
					sub [pcx].FrameOffset, pax
					sub frameAddr, pax
				.ENDIF
				.IF (SDWORD PTR [pcx].FrameOffset < 0)	; End frame
					.IF ([pdx].Looping)
						; Set FrameOffset to last frame OFFSET
						mov pax, [pdx].ByteSize
						sub pax, [pcx].FrameSize	
						mov [pcx].FrameOffset, pax
						add pax, [pdx].Frames
						
						; Get last frame index and add to timer
						mov eax, DWORD PTR [pax]
						push pax
						fld [pcx].Timer
						fiadd DWORD PTR [psp]
						fstp [pcx].Timer
						add psp, SIZEOF BPPtr	; pop
						jmp bpAnimate
					.ELSE
						mov [pcx].TrackPtr, 0
						jmp bpAnimExit
					.ENDIF
				.ENDIF
				mov pax, frameAddr
				mov eax, DWORD PTR [pax]
			.ENDW
		.ELSE						; Positive speed
			.WHILE (SDWORD PTR floatVal >= eax); Progress frame
				mov resFrame, TRUE
				.IF ([pcx].FrameType == BPA_FRAME_PRS)
					add [pcx].FrameOffset, SIZEOF BPAnimFramePRS
					add frameAddr, SIZEOF BPAnimFramePRS
				.ELSEIF ([pcx].FrameType == BPA_FRAME_MATRIX)
					add [pcx].FrameOffset, SIZEOF BPAnimFrameMatrix
					add frameAddr, SIZEOF BPAnimFrameMatrix
				.ELSEIF ([pcx].FrameType == BPA_FRAME_VERTEX)
					mov pax, [pcx].FrameSize
					add [pcx].FrameOffset, pax
					add frameAddr, pax
				.ENDIF
				mov eax, [pdx].ByteSize
				.IF (SDWORD PTR [pcx].FrameOffset >= pax)	; End frame
					.IF ([pdx].Looping)
						; Get last frame's index to subtract from timer
						add pax, [pdx].Frames
						sub pax, [pcx].FrameSize
						mov eax, DWORD PTR [pax]
						push pax
						fld [pcx].Timer
						fisub DWORD PTR [psp]
						fstp [pcx].Timer
						add psp, SIZEOF BPPtr	; pop
						
						; FrameOffset from beginning
						mov [pcx].FrameOffset, 0
						jmp bpAnimate
					.ELSE
						mov [pcx].TrackPtr, 0
						jmp bpAnimExit
					.ENDIF
				.ENDIF
				mov pax, frameAddr
				mov eax, DWORD PTR [pax]
			.ENDW
		.ENDIF
		
		; Interpolate different frame types
		.IF ([pcx].FrameType == BPA_FRAME_PRS)
			mov intStructSize, SIZEOF Vector3
			mov intFrameSize, SIZEOF BPAnimFramePRS
			
			;pop pbx	; Pop current frame
			mov pbx, frameAddr
			add pbx, 4	; Now pbx is Value
			.IF ([pcx].Position)
				.IF ([pcx].Interpolation == BP_INTERPOLATE_CONSTANT)
					invoke Vector3Copy, [pcx].Position, pbx
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR) \
				|| ([pcx].Interpolation == BP_INTERPOLATE_LINEAR_S)
					mov timeOffset, 4			; Byte offset from Frame.Time
					mov pcx, [pcx].Position		; Output to this address
					push bpAnimInterpolatePositionEnd	; To avoid ret
					.IF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR)
						jmp bpAnimInterpolateLinear
					.ELSE
						jmp bpAnimInterpolateLinearS
					.ENDIF
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_CUSTOM)
					invoke [pcx].InterpolProc, pbx, animSpd, 4, \
					[pcx].Position, intStructSize, intFrameSize
				.ENDIF
			.ENDIF
			bpAnimInterpolatePositionEnd:
			
			add pbx, SIZEOF Vector3	; Now pbx is Rotation:Vector3
			mov pcx, BPAnimPlrPtr
			.IF ([pcx].Rotation)
				.IF ([pcx].Interpolation == BP_INTERPOLATE_CONSTANT)
					invoke Vector3Copy, [pcx].Rotation, pbx
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR) \
				|| ([pcx].Interpolation == BP_INTERPOLATE_LINEAR_S)
					mov timeOffset, 4+SIZEOF Vector3
					mov pcx, [pcx].Rotation
					push bpAnimInterpolateRotationEnd
					.IF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR)
						jmp bpAnimInterpolateLinear
					.ELSE
						jmp bpAnimInterpolateLinearS
					.ENDIF
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_CUSTOM)
					invoke [pcx].InterpolProc, pbx, animSpd, 16, \
					[pcx].Rotation, intStructSize, intFrameSize
				.ENDIF
			.ENDIF
			bpAnimInterpolateRotationEnd:
			
			add pbx, SIZEOF Vector3	; Now pbx is Scale:Vector3
			mov pcx, BPAnimPlrPtr
			.IF ([pcx].Scale)
				.IF ([pcx].Interpolation == BP_INTERPOLATE_CONSTANT)
					invoke Vector3Copy, [pcx].Scale, pbx
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR) \
				|| ([pcx].Interpolation == BP_INTERPOLATE_LINEAR_S)
					mov timeOffset, 4+SIZEOF Vector3*2
					mov pcx, [pcx].Scale
					push bpAnimInterpolateEnd
					.IF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR)
						jmp bpAnimInterpolateLinear
					.ELSE
						jmp bpAnimInterpolateLinearS
					.ENDIF
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_CUSTOM)
					invoke [pcx].InterpolProc, pbx, animSpd, 28, \
					[pcx].Scale, intStructSize, intFrameSize
				.ENDIF
			.ENDIF
		.ELSEIF ([pcx].FrameType == BPA_FRAME_MATRIX)
			mov pbx, frameAddr
			add pbx, 4
			
			.IF ([pcx].Matrix)
				.IF ([pcx].Interpolation == BP_INTERPOLATE_CONSTANT)
					;mov pcx, [pcx].Matrix
					;xor pax, pax
					;.WHILE (pax < SIZEOF REAL4 * 16)
					;	IFDEF rax
					;		fld REAL4 PTR [pbx+pax]
					;		fstp REAL4 PTR [pcx+pax]
					;	ELSE
					;		bpMPM REAL4 PTR [pcx+pax], REAL4 PTR [pbx+pax]
					;	ENDIF
					;	add pax, 4
					;.ENDW
					invoke RtlMoveMemory, [pcx].Matrix, pbx, 4*16
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR) \
				|| ([pcx].Interpolation == BP_INTERPOLATE_LINEAR_S)
					mov intStructSize, SIZEOF REAL4 * 16
					mov intFrameSize, SIZEOF BPAnimFrameMatrix
					
					mov timeOffset, 4
					mov pcx, [pcx].Matrix
					push bpAnimInterpolateEnd
					.IF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR)
						jmp bpAnimInterpolateLinear
					.ELSE
						jmp bpAnimInterpolateLinearS
					.ENDIF
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_CUSTOM)
					invoke [pcx].InterpolProc, pbx, animSpd, 4, \
					[pcx].Matrix, SIZEOF REAL4 * 16, SIZEOF BPAnimFrameMatrix
				.ENDIF
			.ENDIF
		.ELSEIF ([pcx].FrameType == BPA_FRAME_VERTEX)
			mov pbx, frameAddr
			add pbx, 4
			
			.IF ([pcx].Mesh)
				bpMPM intStructSize, [pcx].FrameSize	; The mesh itself
				sub intStructSize, 4
				.IF ([pcx].MeshUseNormals)	; The frame data is twice as large
					mov pax, intStructSize
					shr pax, 1	; /2
					mov intStructSize, pax
				.ENDIF
				.IF ([pcx].Interpolation == BP_INTERPOLATE_CONSTANT)
					mov pax, [pcx].Mesh
					ASSUME pax:PTR BPMesh
					; Move frame vertices to the mesh
					IFDEF BP_INTERPOLATION_DYNAMIC
						invoke RtlMoveMemory, [pax].Vertices, pbx, \
						intStructSize
						mov pcx, BPAnimPlrPtr
					ELSE	
						mov [pax].Vertices, pbx
					ENDIF
					.IF ([pcx].MeshUseNormals)
						add pbx, intStructSize
						mov pax, [pcx].Mesh
						; Move frame normals to the mesh
						IFDEF BP_INTERPOLATION_DYNAMIC
							invoke RtlMoveMemory, [pax].Normals, pbx, \
							intStructSize
							mov pcx, BPAnimPlrPtr
						ELSE	
							mov [pax].Normals, pbx
						ENDIF
					.ENDIF
					ASSUME pax:nothing
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR) \
				|| ([pcx].Interpolation == BP_INTERPOLATE_LINEAR_S)
					bpMPM intFrameSize, [pcx].FrameSize	; Time + mesh
					
					; frameAddr is free and will now store interpolation func
					.IF ([pcx].Interpolation == BP_INTERPOLATE_LINEAR)
						mov frameAddr, OFFSET bpAnimInterpolateLinear
					.ELSE
						mov frameAddr, OFFSET bpAnimInterpolateLinearS
					.ENDIF
					
					mov timeOffset, 4
					mov pcx, [pcx].Mesh
					ASSUME pcx:PTR BPMesh
					mov pcx, [pcx].Vertices
					ASSUME pcx:PTR BPAnimPlayer
					push bpAnimInterpolateVerticesEnd
					jmp frameAddr
					bpAnimInterpolateVerticesEnd:
					
					mov pcx, BPAnimPlrPtr
					.IF ([pcx].MeshUseNormals)
						mov pax, intStructSize
						add pbx, pax
						add timeOffset, pax
						mov pcx, [pcx].Mesh
						ASSUME pcx:PTR BPMesh
						mov pcx, [pcx].Normals
						ASSUME pcx:PTR BPAnimPlayer
						push bpAnimInterpolateEnd
						jmp frameAddr				
					.ENDIF
				.ELSEIF ([pcx].Interpolation == BP_INTERPOLATE_CUSTOM)
					bpMPM intFrameSize, [pcx].FrameSize	; Time + mesh
					mov timeOffset, 4
					ASSUME pdx:PTR BPMesh
					mov pdx, [pcx].Mesh
					invoke [pcx].InterpolProc, pbx, animSpd, timeOffset, \
					[pdx].Vertices, intStructSize, intFrameSize
					
					mov pcx, BPAnimPlrPtr
					.IF ([pcx].MeshUseNormals)
						mov pax, intStructSize
						add pbx, pax
						add timeOffset, pax
						mov pdx, [pcx].Mesh
						invoke [pcx].InterpolProc, pbx, animSpd, timeOffset, \
						[pdx].Normals, intStructSize, intFrameSize
					.ENDIF
					ASSUME pdx:nothing
				.ENDIF
			.ENDIF
		.ENDIF
		bpAnimInterpolateEnd:
		
		mov pcx, BPAnimPlrPtr
		fld animSpd			; Inc timer
		fadd [pcx].Timer
		fstp [pcx].Timer
		
		ASSUME pdx:nothing
	.ENDIF
	
	bpAnimExit:
	
	pop pbx
	mov pax, resFrame
	ret
	
	bpAnimInterpolateLinear:
		mov pdx, pbx			; pbx is ptr to the current frame's value
		.IF (animSpd & FLT_NEG)	; Get previous frame value in pdx
			add pbx, intFrameSize	
		.ELSE
			sub pdx, intFrameSize
		.ENDIF
		; Calculate lerp factor based on Timer position between frames
		push pbx			; Get frame indexes (time values)
		push pcx
		push pdx
		sub pbx, timeOffset	; The offset from first 4 bytes = Frame.Time
		sub pdx, timeOffset
		mov pcx, BPAnimPlrPtr
		fld [pcx].Timer
		fisub DWORD PTR [pdx]
		fild DWORD PTR [pbx]
		fisub DWORD PTR [pdx]
		fdiv
		fstp floatVal
		pop pdx
		pop pcx
		pop pbx
			
		xor pax, pax
		.WHILE (pax < intStructSize)
			fld REAL4 PTR [pbx+pax]	; B value (current frame)
			fsub REAL4 PTR [pdx+pax]; A value
			
			fmul floatVal
			fadd REAL4 PTR [pdx+pax]
			fstp REAL4 PTR [pcx]
			
			add pcx, 4	; Output offset
			add pax, 4	; i++
		.ENDW
		pop pax	; label from stack
		jmp pax
	
	bpAnimInterpolateLinearS:
		mov pdx, pbx			; pbx is ptr to the current frame's value
		.IF (animSpd & FLT_NEG)	; Get previous (or next) frame value in pdx
			add pdx, intFrameSize	
		.ELSE
			sub pdx, intFrameSize
		.ENDIF
		push pbx			; Calculate time distance between two frames
		push pdx
		sub pbx, timeOffset	; The offset from first 4 bytes = Frame.Time
		sub pdx, timeOffset
		fild DWORD PTR [pbx]
		.IF (animSpd & FLT_NEG)
			fisubr DWORD PTR [pdx]
		.ELSE
			fisub DWORD PTR [pdx]
		.ENDIF
		pop pdx
		pop pbx
		fstp floatVal	; Frame[i].Time - Frame[i-1].Time
		
		; Calculate lerp factor based on speed and distance between frames
		fld animSpd	; (Speed * FPS * Delta)
		fabs
		fdiv floatVal
		fmul bpAnimInterpolateSpeed
		fstp fact
		IFNDEF BP_INTERPOLATION_UNCLAMPED
			invoke flClamp, fact, 0, 1065353216	; fact, 0, 1.0
			mov fact, eax
		ENDIF
			
		xor pax, pax
		.WHILE (pax < intStructSize)
			fld REAL4 PTR [pbx+pax]	; Desired value (current frame)
			fsub REAL4 PTR [pcx]	; Current value
			
			fmul fact
			fadd REAL4 PTR [pcx]
			fstp REAL4 PTR [pcx]
			
			add pcx, 4	; Output offset
			add pax, 4	; i++
		.ENDW
		pop pax	; label from stack
		jmp pax
		
	ASSUME pcx:nothing
bpProcessAnimPlayer ENDP
ENDIF
ENDIF

ELSE
	ECHO BP3D: Duplicate include file BP3DImporters.inc
ENDIF
