; SPDX-License-Identifier: Apache-2.0
; Copyright 2026-2027 Johannes Möller, Syhra
;
; sha.inc - Rechenkern von SHA-256 und ChaCha20 (aufgerufen aus trkrypto.c)
;
; void ShaBlock(dword *h): einen Block einrechnen. Die 16 Worte des Blocks
; stehen in shaW[0..15], h ist der Zwischenstand. Hier verbringt das Programm
; beim Oeffnen fast die ganze Zeit. Es gibt zwei Fassungen:
;   386 und hoeher  mit 32-Bit-Registern. GeoWorks 1 sichert deren obere
;                   Haelften beim Threadwechsel nicht. Darum sind fuer die Dauer
;                   eines Blocks (Bruchteil einer Millisekunde) die Interrupts
;                   aus, und die ganzen Register werden gerettet.
;   8086 und 286    alles in 16-Bit-Haelften, DX:AX und BX:CX
; Beide liefern dasselbe, tests/run_tests.py vergleicht sie mit hashlib.

segment _DATA                       ; nicht CONST: dort waechst gerade die Tabelle GEORELOC
 align 2
shaK:
 dd 0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5
 dd 0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174
 dd 0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da
 dd 0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967
 dd 0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85
 dd 0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070
 dd 0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3
 dd 0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
segment _BSS
global _shaW
global _shaS
 alignb 4
_shaW: resd 64                      ; gedehnter Block
_shaS: resd 8                       ; a bis h waehrend der Runden
segment _DATA
global _cpu386
_cpu386: db 0                       ; 1 = 32-Bit-Fassung benutzen
segment _TEXT

; void CpuTest(void): Bits 12 bis 14 des Statusworts lassen sich erst ab dem
; 386 frei setzen; beim 8086 sind sie immer 1, beim 286 (Real Mode) immer 0
global _CpuTest
_CpuTest:
 push bx
 pushf
 mov ax,0x7000
 push ax
 popf
 pushf
 pop ax
 xor bx,bx
 push bx
 popf
 pushf
 pop bx
 popf
 and ax,0x7000
 jz .old                            ; 286
 and bx,0xf000
 cmp bx,0xf000
 je .old                            ; 8086
 mov byte [cs:_cpu386],1
.old:
 pop bx
 ret

; eine Runde: a bis h sind Abstaende in shaS, die von Runde zu Runde um einen
; Platz weiterruecken; %9 = Abstand in shaK und shaW, SI zaehlt je acht Runden
%macro ROUND32 9
 mov eax,[_shaS+%5]                 ; EDX = h + S1(e) + Ch(e,f,g) + K + W
 mov edx,eax
 ror edx,14
 xor edx,eax
 ror edx,5
 xor edx,eax
 ror edx,6
 mov ecx,[_shaS+%6]
 xor ecx,[_shaS+%7]
 and ecx,eax
 xor ecx,[_shaS+%7]
 add edx,ecx
 add edx,[_shaS+%8]
 add edx,[shaK+si+%9]
 add edx,[_shaW+si+%9]
 add [_shaS+%4],edx
 mov eax,[_shaS+%1]                 ; h = EDX + S0(a) + Maj(a,b,c)
 mov ecx,eax
 ror ecx,9
 xor ecx,eax
 ror ecx,11
 xor ecx,eax
 ror ecx,2
 add edx,ecx
 mov ebx,eax
 or ebx,[_shaS+%2]
 and ebx,[_shaS+%3]
 and eax,[_shaS+%2]
 or ebx,eax
 add edx,ebx
 mov [_shaS+%8],edx
%endmacro

; DX:AX um ein Bit nach links bzw. rechts drehen; ROR1 benutzt CX
%macro ROL1 0
 shl ax,1
 rcl dx,1
 adc ax,0
%endmacro
%macro ROR1 0
 mov cx,ax
 shr cx,1
 rcr dx,1
 rcr ax,1
%endmacro
; um acht Bit nach rechts
%macro ROR8 0
 mov cl,al
 mov al,ah
 mov ah,dl
 mov dl,dh
 mov dh,cl
%endmacro
%macro XORM 1                       ; DX:AX ^= Speicher
 xor ax,[%1]
 xor dx,[%1+2]
%endmacro
%macro ADDM 1                       ; DI:BP += Speicher
 add bp,[%1]
 adc di,[%1+2]
%endmacro

%macro ROUND16 9
 mov ax,[_shaS+%5]
 mov dx,[_shaS+%5+2]
 xchg ax,dx                         ; 14 nach rechts = 16, dann 2 zurueck
 ROL1
 ROL1
 XORM _shaS+%5
 ROR8                               ; 5 = 8, dann 3 zurueck
 ROL1
 ROL1
 ROL1
 XORM _shaS+%5
 ROR8                               ; 6 = 8, dann 2 zurueck
 ROL1
 ROL1
 mov bp,ax                          ; DI:BP = S1(e)
 mov di,dx
 mov ax,[_shaS+%6]                  ; Ch(e,f,g)
 xor ax,[_shaS+%7]
 and ax,[_shaS+%5]
 xor ax,[_shaS+%7]
 mov dx,[_shaS+%6+2]
 xor dx,[_shaS+%7+2]
 and dx,[_shaS+%5+2]
 xor dx,[_shaS+%7+2]
 add bp,ax
 adc di,dx
 ADDM _shaS+%8
 ADDM shaK+si+%9
 ADDM _shaW+si+%9
 add [_shaS+%4],bp
 adc [_shaS+%4+2],di
 mov ax,[_shaS+%1]
 mov dx,[_shaS+%1+2]
 ROR8                               ; 9 = 8 und 1
 ROR1
 XORM _shaS+%1
 ROR8                               ; 11 = 8 und 3
 ROR1
 ROR1
 ROR1
 XORM _shaS+%1
 ROR1                               ; 2
 ROR1
 add bp,ax
 adc di,dx
 mov ax,[_shaS+%1]                  ; Maj(a,b,c)
 mov bx,ax
 or bx,[_shaS+%2]
 and bx,[_shaS+%3]
 and ax,[_shaS+%2]
 or ax,bx
 mov dx,[_shaS+%1+2]
 mov bx,dx
 or bx,[_shaS+%2+2]
 and bx,[_shaS+%3+2]
 and dx,[_shaS+%2+2]
 or dx,bx
 add bp,ax
 adc di,dx
 mov [_shaS+%8],bp
 mov [_shaS+%8+2],di
%endmacro

; acht Runden mit dem Makro %1, danach stehen a bis h wieder an ihrem Platz
%macro EIGHT 1
 %1  0, 4, 8,12,16,20,24,28, 0
 %1 28, 0, 4, 8,12,16,20,24, 4
 %1 24,28, 0, 4, 8,12,16,20, 8
 %1 20,24,28, 0, 4, 8,12,16,12
 %1 16,20,24,28, 0, 4, 8,12,16
 %1 12,16,20,24,28, 0, 4, 8,20
 %1  8,12,16,20,24,28, 0, 4,24
 %1  4, 8,12,16,20,24,28, 0,28
%endmacro

global _ShaBlock
_ShaBlock:
 push bp
 mov bp,sp
 push bx
 push cx
 push dx
 push si
 push di
 push es
 push ds
 pop es
 cld
 mov si,[bp+4]                      ; h -> shaS
 mov di,_shaS
 mov cx,16
 rep movsw
 push bp
 cmp byte [_cpu386],0
 jne .fast
 call sha16
 jmp .sum
.fast:
 call sha32
.sum:
 pop bp
 mov si,_shaS                       ; h += shaS
 mov di,[bp+4]
 mov cx,8
.a:
 lodsw
 add [di],ax
 lodsw
 adc [di+2],ax
 add di,4
 loop .a
 pop es
 pop di
 pop si
 pop dx
 pop cx
 pop bx
 pop bp
 ret

cpu 386
sha32:
 pushf
 cli
 push eax
 push ebx
 push ecx
 push edx
 mov si,64
.w:                                 ; Block auf 64 Worte dehnen
 mov eax,[_shaW+si-60]
 mov ecx,eax
 mov edx,eax
 ror eax,7
 ror ecx,18
 shr edx,3
 xor eax,ecx
 xor eax,edx
 mov ebx,[_shaW+si-8]
 mov ecx,ebx
 mov edx,ebx
 ror ebx,17
 ror ecx,19
 shr edx,10
 xor ebx,ecx
 xor ebx,edx
 add eax,ebx
 add eax,[_shaW+si-28]
 add eax,[_shaW+si-64]
 mov [_shaW+si],eax
 add si,4
 cmp si,256
 jb .w
 xor si,si
.r:
 EIGHT ROUND32
 add si,32
 cmp si,256
 jae .e
 jmp .r
.e:
 xor ecx,ecx
 pop edx
 pop ecx
 pop ebx
 pop eax
 popf
 ret
cpu 8086

sha16:
 mov si,64
.w:
 mov ax,[_shaW+si-60]               ; s0 = ror7 ^ ror18 ^ shr3
 mov dx,[_shaW+si-58]
 mov bp,ax
 mov di,dx
 ROR8                               ; 7 = 8, dann 1 zurueck
 ROL1
 push ax
 push dx
 mov ax,di                          ; 18 = 16 und 2 (Haelften vertauscht)
 mov dx,bp
 ROR1
 ROR1
 pop bx
 xor dx,bx
 pop bx
 xor ax,bx
 shr di,1
 rcr bp,1
 shr di,1
 rcr bp,1
 shr di,1
 rcr bp,1
 xor ax,bp
 xor dx,di
 add ax,[_shaW+si-28]
 adc dx,[_shaW+si-26]
 add ax,[_shaW+si-64]
 adc dx,[_shaW+si-62]
 mov [_shaW+si],ax
 mov [_shaW+si+2],dx
 mov ax,[_shaW+si-6]                ; s1 = ror17 ^ ror19 ^ shr10
 mov dx,[_shaW+si-8]                ; gleich um 16 gedreht geholt
 mov bp,dx                          ; DI:BP = x
 mov di,ax
 ROR1                               ; 17
 push ax
 push dx
 ROR1
 ROR1                               ; 19
 pop bx
 xor dx,bx
 pop bx
 xor ax,bx
 mov cx,bp                          ; shr 10 = 8 und 2
 mov cl,ch
 mov bx,di
 mov ch,bl
 mov bl,bh
 xor bh,bh
 shr bx,1
 rcr cx,1
 shr bx,1
 rcr cx,1
 xor ax,cx
 xor dx,bx
 add [_shaW+si],ax
 adc [_shaW+si+2],dx
 add si,4
 cmp si,256
 jae .s
 jmp .w
.s:
 xor si,si
.r:
 EIGHT ROUND16
 add si,32
 cmp si,256
 jae .e
 jmp .r
.e:
 ret

; void SwapCopy(void *d, const void *s, word n): n 32-Bit-Zahlen kopieren und
; dabei ihre Bytes umdrehen (SHA-256 rechnet mit dem hoechsten Byte zuerst)
global _SwapCopy
_SwapCopy:
 push bp
 mov bp,sp
 push cx
 push dx
 push si
 push di
 push es
 push ds
 pop es
 mov di,[bp+4]
 mov si,[bp+6]
 mov cx,[bp+8]
 cld
.l:
 lodsw
 xchg al,ah
 mov dx,ax
 lodsw
 xchg al,ah
 stosw
 mov ax,dx
 stosw
 loop .l
 pop es
 pop di
 pop si
 pop dx
 pop cx
 pop bp
 ret

; void ChaRounds(dword *x): die 20 Runden von ChaCha20 ueber 16 Worte.
; QUARTER a,b,c,d: Abstaende der vier Worte ab SI; DX:AX und DI:BX rechnen
%macro HALF 4                       ; x += y; z ^= x; z drehen um %4
 mov ax,[si+%1]
 mov dx,[si+%1+2]
 add ax,[si+%2]
 adc dx,[si+%2+2]
 mov [si+%1],ax
 mov [si+%1+2],dx
 xor ax,[si+%3]
 xor dx,[si+%3+2]
 %if %4 = 16
 mov [si+%3],dx
 mov [si+%3+2],ax
 %elif %4 = 12                      ; 12 = 16, dann 4 zurueck
 xchg ax,dx
 ROR1
 ROR1
 ROR1
 ROR1
 mov [si+%3],ax
 mov [si+%3+2],dx
 %elif %4 = 8
 mov [si+%3+1],al
 mov [si+%3+2],ah
 mov [si+%3+3],dl
 mov [si+%3],dh
 %else                              ; 7 = 8, dann 1 zurueck
 mov cl,dh
 mov dh,dl
 mov dl,ah
 mov ah,al
 mov al,cl
 ROR1
 mov [si+%3],ax
 mov [si+%3+2],dx
 %endif
%endmacro
%macro QUARTER 4
 HALF %1*4,%2*4,%4*4,16
 HALF %3*4,%4*4,%2*4,12
 HALF %1*4,%2*4,%4*4,8
 HALF %3*4,%4*4,%2*4,7
%endmacro
global _ChaRounds
_ChaRounds:
 push bp
 mov bp,sp
 push cx
 push dx
 push si
 mov si,[bp+4]
 mov bp,10
.l:
 QUARTER 0,4,8,12
 QUARTER 1,5,9,13
 QUARTER 2,6,10,14
 QUARTER 3,7,11,15
 QUARTER 0,5,10,15
 QUARTER 1,6,11,12
 QUARTER 2,7,8,13
 QUARTER 3,4,9,14
 dec bp
 jz .e
 jmp .l
.e:
 pop si
 pop dx
 pop cx
 pop bp
 ret
