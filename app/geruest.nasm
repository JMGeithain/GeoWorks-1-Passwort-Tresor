; SPDX-License-Identifier: Apache-2.0
; Copyright 2026-2027 Johannes Möller, Syhra
;
; Passwort-Tresor fuer GeoWorks 1.* (Ensemble 1.2 / GeoWorks 1.28), 8086
; geruest.nasm - die Verbindung zwischen GEOS und dem Programm in C
;
; Hier stehen
;  * die Methoden des Prozesses und des Vis-Objekts (Fenster auf und zu,
;    Zeichnen, Maus, Tasten, Menues); sie rufen die Funktionen Game... in
;    tresor.c auf
;  * der Tick, der alles am Laufen haelt, auch wenn das Fenster ein Symbol
;    ist: Zwischenablage leeren und Verschliessen muessen dann weitergehen
;  * der Info-Dialog
;  * die Funktionen K... aus geos.h: Kernelaufrufe fuer das C-Programm
;  * die Hilfsfunktionen des Compilers fuer 32-Bit-Zahlen
;
; Code und Daten liegen in einem Segment, das GEOS als Code-Ressource laedt:
; CS = DS im C-Programm. In den Methoden zeigt DS dagegen auf die
; Prozessdaten von GEOS (V_...). CCALL schaltet um.
;
; Geruest aus der LED-Maschine 1.2. Mit -dENGLISH entsteht die englische
; Ausgabe.
bits 16
cpu 8086
segment _TEXT  public align=1 class=CODE use16
segment CONST  public align=2 class=DATA use16
segment CONST2 public align=2 class=DATA use16
segment _DATA  public align=2 class=DATA use16
segment _BSS   public align=2 class=BSS use16
group DGROUP _TEXT CONST CONST2 _DATA _BSS

; Fuer tools/pack_geo.py: KCALL = Fernaufruf des Kernels ueber seine Nummer,
; LIBCALL = Fernaufruf einer Bibliothek (0 = ui). Jede Stelle kommt mit
; ihrer Bibliothek (0FFFFh = Kernel) in die Tabelle GEORELOC, jede Methode des
; Prozesses in die Tabelle GEOMETHO.
%define LIB_UI 0
segment CONST
 db 'GEORELOC'
 dw (rel_end-rel_start)/4
rel_start:
segment _TEXT
%macro LIBCALL 2
%%c: db 0x9a
 dw %2,0
segment CONST
 dw %%c+1,%1
segment _TEXT
%endmacro
%macro KCALL 1
 LIBCALL 0xffff,%1
%endmacro
; CCALL name [, Bytes Parameter]: C-Funktion mit DS = ES = CS aufrufen. Die
; Parameter liegen schon auf dem Stapel, der letzte zuerst; vorher hat CSAVE
; die Segmente gerettet. Ergebnis in AX.
%macro CSAVE 0
 push ds
 push es
%endmacro
%macro CCALL 1-2 0
 extern %1
 push cs
 pop ds
 push cs
 pop es
 cld
 call %1
 %if %2
 add sp,%2
 %endif
 pop es
 pop ds
%endmacro

%define PROCESS_CLASS 0x40

; Prozessdaten, wie in der SDK-Vorlage / Sokoban
%define V_WIN     0xAE
%define V_ODS     0xC0
%define V_OSI     0xC2
%define VIS_CLASS 0x100
%define V_FW   0xC4
%define V_FH   0xC6
%define V_WTAB 0xC8
%define V_INFO 0xCA
%define UI_RES   3
%define D_PRIM   0x24               ; Hauptfenster (GenPrimary)
%define D_DLG    0xac               ; Info-Dialog
%define FONT_BERK 0x0202
%define C_DLG    7
%define VIS_RES   11
%define VIS_CHUNK 0x22
%define MSG_TICK  0x0c30

%macro VIS_ENTER 0
 mov [es:V_ODS],ds
 mov [es:V_OSI],si
 push es
 pop ds
 mov [cs:dgr],es
%endmacro

; Der Linker verlangt einen Anfang; GEOS benutzt ihn nicht
..start:
 retf

; Methoden des Prozesses, Reihenfolge und Zahl wie in tools/geruest.geo
segment _DATA
 db 'GEOMETHO'
 dw 10
 dw 0x0a01,app_open, 0x0a03,app_close, 0x0004,meta_attach
 dw 0x0057,view_closed, 0x0049,info_exposed, 0x007b,info_kbd
 dw 0x0c03,info_menu, 0x0c04,info_ok, MSG_TICK,tick, 0x0005,meta_detach
; Methoden des Vis-Objekts: erst alle Nachrichten, dann alle Adressen
 db 'G1VISCLS'
 dw 28
 dw 0x2071,0x0049,0x007b,0x00c3,0x0057,0x007a,0x00c4,0x00cb
 dw 0x0c10,0x0c11,0x0c12,0x0c13,0x0c14
 dw 0x0c20,0x0c21,0x0c22,0x0c23,0x0c24,0x0c25
 dw 0x0c26,0x0c27,0x0c28,0x0c29
 dw 0x0c2a,0x0c2b,0x0c2c,0x0c2d,0x0c2e
 dw vis_draw,vis_exposed,vis_kbd_char,vis_start_select,vis_closed
 dw vis_ptr,vis_end_select,vis_drag_select
 dw m_open,m_lock,m_master,m_backup,m_restore
 dw m_new,m_edit,m_delete,m_user,m_pass,m_show
 dw m_cut,m_copy,m_paste,m_all
 dw m_t1,m_t3,m_t10,m_t0,m_full
segment _TEXT

app_open:
 push es
 pop ds
 mov word [V_WIN],0
 mov di,PROCESS_CLASS
 KCALL 489                       ; ObjCallSuperNoLock
 retf

; Programmende: erst den Tick anhalten, bevor das Fenster verschwindet. Ein
; Tick, der dabei noch zeichnet, endet in "bad handle passed to system".
meta_detach:
 mov word [es:V_WIN],0
 mov byte [cs:closing],1
 cmp byte [cs:inited],0
 je .super
 push ax
 push bx
 push cx
 push dx
 push si
 push bp
 CSAVE
 CCALL _GameExit
 pop bp
 pop si
 pop dx
 pop cx
 pop bx
 pop ax
.super:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

app_close:
 mov word [es:V_WIN],0
 xor cx,cx
 retf

meta_attach:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

view_closed:
 cmp word [V_INFO],0
 je .main
 mov word [V_INFO],0
 jmp .super
.main:
 mov word [V_WIN],0
.super:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

; ---------------------------------------------------------------- Info-Dialog
; Unveraendert aus Kullerbunt 1.1 (BeispielApp 2.4).
info_menu:
 mov word [V_INFO],1
 mov ax,0x4197                    ; MSG_GEN_INTERACTION_INITIATE
 mov si,D_DLG
 call info_ui_call
 retf

info_ok:
 retf

info_kbd:
 test dl,0x81
 jnz .pass
 cmp cl,0x1b                      ; ESC
 jne .pass
 cmp word [V_INFO],1
 jne .pass
 mov ax,0x419a                    ; MSG_GEN_INTERACTION_DISMISS
 mov si,D_DLG
 call info_ui_call
 retf
.pass:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

info_ui_call:
 push bx
 push di
 push ax
 mov bx,UI_RES
 KCALL 150                        ; GeodeGetResourceHandle
 pop ax
 mov di,0x80c0
 KCALL 169                        ; ObjMessage (call)
 pop di
 pop bx
 ret

info_exposed:
 mov di,cx
 KCALL 211                        ; GrCreateState
 KCALL 446                        ; GrBeginUpdate
 call info_bounds
 call info_paint
 KCALL 447                        ; GrEndUpdate
 KCALL 212                        ; GrDestroyState
 retf

info_bounds:
 push di
 KCALL 440                        ; GrGetWinBounds
 pop di
 push ax
 push bx
 push cx
 push dx
 mov si,ax
 or si,bx
 jz .not
 mov dx,ax
 xor cx,cx
 xor ax,ax
 push di
 KCALL 310                        ; GrApplyTranslation
 pop di
.not:
 pop dx
 pop cx
 pop bx
 pop ax
 sub cx,ax
 sub dx,bx
 inc cx
 inc dx
 mov [V_FW],cx
 mov [V_FH],dx
 ret

info_paint:
 mov al,C_DLG
 push di
 xor ah,ah
 KCALL 355                        ; GrSetAreaColor
 pop di
 xor ax,ax
 xor bx,bx
 mov cx,[V_FW]
 mov dx,[V_FH]
 push di
 KCALL 336                        ; GrFillRect
 pop di
 mov al,0
 push di
 xor ah,ah
 KCALL 359                        ; GrSetTextColor
 pop di
 mov si,info_tab
.l:
 mov al,[cs:si]
 or al,al
 jz .d
 mov bx,[cs:si+1]
 add si,3
 cmp al,1
 je .logo
 xor ah,ah
 push si
 push bx
 call info_font
 pop bx
 pop si
 call info_center
.skip:
 mov al,[cs:si]
 inc si
 or al,al
 jnz .skip
 jmp .l
.logo:
 push si
 mov ax,[V_FW]
 sub ax,72
 sar ax,1
 push di
 push ds
 push cs
 pop ds
 mov si,logo_bmp
 xor dx,dx
 xor cx,cx
 KCALL 326                        ; GrDrawBitmap
 pop ds
 pop di
 pop si
 jmp .l
.d:
 ret

info_font:
 push di
 mov bx,_bw10
 cmp ax,12
 jb .t
 mov bx,_bw12
.t:
 mov [V_WTAB],bx
 mov dx,ax
 mov cx,FONT_BERK
 xor ah,ah
 KCALL 366                        ; GrSetFont
 pop di
 push di
 xor al,al
 mov ah,0xff
 KCALL 362                        ; GrSetTextStyle
 pop di
 ret

info_center:
 push bx
 xor dx,dx
 push si
.w:
 mov al,[cs:si]
 or al,al
 jz .e
 inc si
 sub al,0x20
 jb .w
 xor ah,ah
 mov bx,ax
 add bx,[V_WTAB]
 mov al,[cs:bx]
 add dx,ax
 jmp .w
.e:
 pop si
 pop bx
 mov ax,[V_FW]
 sub ax,dx
 sar ax,1
 jns .x
 xor ax,ax
.x:
 push di
 push si
 push ds
 push cs
 pop ds
 xor cx,cx
 KCALL 330                        ; GrDrawText
 pop ds
 pop si
 pop di
 ret

segment _DATA
; Groesse, y, Text (GEOS-Zeichen: 0x8A ae, 0x9A oe, 0x9F ue, 0xA7 sz)
%macro INFO 3+
 db %1
 dw %2
 db %3,0
%endmacro
info_tab:
%ifdef ENGLISH
 INFO 12,6,'Password Vault'
%else
 INFO 12,6,'Passwort-Tresor'
%endif
 INFO 12,24,'Version 1.0'
 db 1
 dw 46
%ifdef ENGLISH
 INFO 10,126,'Keeps your passwords encrypted'
 INFO 10,140,'behind one master password'
 INFO 10,154,'for GeoWorks 1.*'
%else
 INFO 10,126,'Verwahrt Zugangsdaten verschl',0x9F,'sselt'
 INFO 10,140,'hinter einem Hauptpasswort'
 INFO 10,154,'f',0x9F,'r GeoWorks 1.*'
%endif
 INFO 12,174,'2027 ',0xA9,' by M',0x9A,'llerjaner'
 INFO 12,192,'Johannes M',0x9A,'ller, Syhra'
%ifdef ENGLISH
 INFO 10,212,'Programmed with the help of AI'
 INFO 10,226,'(Muse, ChatGPT and Claude)'
 INFO 10,244,'Apache License 2.0'
%else
 INFO 10,212,'Programmiert mit Hilfe von KI'
 INFO 10,226,'(Muse, ChatGPT und Claude)'
 INFO 10,244,'Apache-Lizenz 2.0'
%endif
 INFO 10,258,'Build: 20270101-TRSR1'
 db 0
segment _TEXT

; ---------------------------------------------------------------- Menues
; Die Nummern MENU_... stehen in tresor.c. Gezeichnet wird beim naechsten Tick.
%macro MENU 2
%1:
 mov bx,%2
 jmp menu
%endmacro
 MENU m_open,0
 MENU m_lock,1
 MENU m_master,2
 MENU m_backup,3
 MENU m_restore,4
 MENU m_new,5
 MENU m_edit,6
 MENU m_delete,7
 MENU m_user,8
 MENU m_pass,9
 MENU m_show,10
 MENU m_cut,11
 MENU m_copy,12
 MENU m_paste,13
 MENU m_all,14
 MENU m_t1,15
 MENU m_t3,16
 MENU m_t10,17
 MENU m_t0,18
 MENU m_full,19
menu:
 VIS_ENTER
 cmp byte [cs:inited],0
 je vis_ret
 push bp
 CSAVE
 push bx
 CCALL _GameMenu,2
 pop bp
 jmp vis_ret

; ---------------------------------------------------------------- Vis-Objekt
; Das Fenster soll (neu) gezeichnet werden; BP = GState. Beim ersten Mal
; beginnt hier auch das Programm.
vis_draw:
 VIS_ENTER
 mov word [V_WIN],1
 mov di,bp
 push bp
 cmp byte [cs:inited],0
 je .first
 jmp .paint
.first:
 push di
 CSAVE
 CCALL _GameInit
 pop di
 or ax,ax
 jz .nomem
 mov byte [cs:inited],1
.paint:
 call win_bounds
 CSAVE
 push word [cs:vh]
 push word [cs:vw]
 CCALL _GameDraw,4
 cmp byte [cs:running],0
 jne .r
 mov byte [cs:running],1
 call post_tick
.r:
 pop bp
 jmp vis_ret
.nomem:                                 ; kein Speicher: leere graue Flaeche
 push di
 mov ax,8
 KCALL 355                       ; GrSetAreaColor
 pop di
 xor ax,ax
 xor bx,bx
 mov cx,4000
 mov dx,3000
 KCALL 336                       ; GrFillRect
 jmp .r

vis_exposed:
 VIS_ENTER
 mov word [V_WIN],1
 mov ax,0x0049
 jmp vis_super

; Fenster zu oder Symbol: der Tick muss anhalten (Zeichnen ohne Fenster ist
; ein schwerer Fehler) und der Lautsprecher schweigen.
vis_closed:
 VIS_ENTER
 mov word [V_WIN],0
 push cx
 push dx
 push bp
 CSAVE
 CCALL _GameHide
 pop bp
 pop dx
 pop cx
 mov ax,0x0057
 jmp vis_super

vis_ret:
 mov si,[V_OSI]
 mov ds,[V_ODS]
 retf

vis_super:
 push ds
 pop es
 mov si,[V_OSI]
 mov ds,[V_ODS]
 mov di,VIS_CLASS
 KCALL 489
 retf

; Taste: CX = Zeichen (CH = FFh: Steuertaste), DL Bit 0 = losgelassen,
; Bit 2 = erster Druck, Bit 7 = Umschalttaste u. ae. selbst; DH = gehaltene
; Alt- und Strg-Tasten (obere vier Bits)
pad_tab: db 0x98,0x95,0x91,0x97,0x93,0,0x92,0x94,0x90,0x96   ; Ziffern 0 .. 9
vis_kbd_char:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .pass
 test dl,0x81
 jnz .pass
 test dh,0xf0                    ; mit Alt oder Strg: Buchstaben gehoeren den
 jz .plain                        ; Menues, alles andere kommt von AltGr
 test dh,0xc0                    ; nur mit Strg: was das Textfeld kennt
 jnz .alt
 or ch,ch                        ; Buchstaben sind Kurztasten, siehe pack_geo.py
 jz .alt
 cmp cl,0x92                     ; Pfeil rechts, links, Pos1, Ende
 jb .alt
 cmp cl,0x95
 jbe .plain
 cmp cl,0x98                     ; Einfg
 je .plain
.alt:
 or ch,ch
 jnz .pass
 cmp cl,0x20
 jbe .pass
 mov al,cl
 or al,0x20
 cmp al,'a'
 jb .plain
 cmp al,'z'
 jbe .pass
.plain:
 mov ax,cx
 cmp ah,0xff
 je .ctrl
 xor ah,ah
 cmp al,0x20                     ; Eingabe, Tab ... auch ohne FFh
 jae .key
 mov ah,0xff
.ctrl:
.key:
 push cx
 push dx
 push bp
 xor bx,bx
 cmp ah,0xff
 jne .nopad
 cmp al,0x20                     ; FFh mit einem druckbaren Zeichen: eine Taste,
 jb .nopad                       ; die auf dem Ziffernblock dieses Zeichen hat
 cmp al,0x7e
 ja .nopad
 test dl,0x10                    ; Bit 4: nicht vom Ziffernblock, sondern eine
 jz .digit                       ; graue Pfeiltaste mit Umschalttaste
 cmp al,0x30
 jb .digit
 cmp al,0x39
 ja .digit
 mov bx,ax
 mov al,[cs:bx+pad_tab-0xff30]
 mov bx,2
 jmp .nopad
.digit:
 xor ah,ah
.nopad:
 test dl,4
 jnz .first
 inc bx
.first:
 test dh,0x0c                    ; Umschalttaste
 jz .nosh
 or bl,2
.nosh:
 test dh,0x30                    ; Strg
 jz .noct
 or bl,4
.noct:
 CSAVE
 push bx
 push ax
 CCALL _GameKey,4
 pop bp
 pop dx
 pop cx
 or ax,ax
 jz .pass
 mov ax,0x8000
 jmp vis_ret
.pass:
 mov ax,0x007b
 jmp vis_super

; Linke Maustaste gedrueckt: CX, DX = Stelle im Fenster
vis_start_select:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .r
 push bp
 CSAVE
 push dx
 push cx
 CCALL _GameClick,4
 pop bp
.r:
 mov ax,0x8000
 jmp vis_ret

vis_end_select:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .r
 push bp
 CSAVE
 push dx
 push cx
 CCALL _GameRelease,4
 pop bp
.r:
 mov ax,0x8000
 jmp vis_ret

vis_drag_select:
 VIS_ENTER
 mov ax,0x8000
 jmp vis_ret

; Maus bewegt: BP = Tasten
vis_ptr:
 VIS_ENTER
 cmp byte [cs:inited],0
 je .s
 push cx
 push dx
 push bp
 mov ax,bp
 and ax,0x803c
 CSAVE
 push ax
 push dx
 push cx
 CCALL _GamePtr,6
 pop bp
 pop dx
 pop cx
.s:
 mov ax,0x007a
 jmp vis_super

; ---------------------------------------------------------------- Tick
; Die Nachricht wird erst am Ende neu abgeschickt; so staut sich auf langsamen
; Rechnern nichts.
post_tick:
 KCALL 149                       ; GeodeGetProcessHandle -> BX
 mov ax,MSG_TICK
 xor cx,cx
 xor si,si
 xor dx,dx
 xor bp,bp
 mov di,0x4000                   ; MF_FORCE_QUEUE
 KCALL 169                       ; ObjMessage
 ret

tick:
 push es
 pop ds
 mov [cs:dgr],es
 cmp byte [cs:closing],0
 je .on
 mov byte [cs:running],0         ; Programmende: anhalten
 retf
.on:
 CSAVE
 CCALL _GameStep
 cmp word [V_WIN],0              ; Fenster ist ein Symbol: nicht zeichnen,
 je .sleep                        ; die Zeit laeuft aber weiter
 or ax,ax
 jz .sleep
 call gs_begin
 jc .sleep
 CSAVE
 push word [cs:vh]
 push word [cs:vw]
 CCALL _GamePaint,4
 call gs_end
.sleep:
 CSAVE
 CCALL _GameSleep
 KCALL 184                       ; TimerSleep
 call post_tick
 retf

; GState ausserhalb von MSG_VIS_DRAW; CF = 1: kein Fenster
gs_begin:
 mov ax,[V_ODS]
 mov [cs:sv_ods],ax
 mov ax,[V_OSI]
 mov [cs:sv_osi],ax
 mov bx,VIS_RES
 KCALL 150                       ; GeodeGetResourceHandle
 mov si,VIS_CHUNK
 mov ax,0x2063                   ; MSG_VIS_VUP_CREATE_GSTATE
 mov di,0x8080
 KCALL 169                       ; ObjMessage
 mov di,bp
 or di,di
 jz .no
 call win_bounds
 clc
 ret
.no:
 call gs_restore
 stc
 ret

gs_end:
 mov di,[cs:gstate]
 KCALL 212                       ; GrDestroyState
gs_restore:
 mov ax,[cs:sv_ods]
 mov [V_ODS],ax
 mov ax,[cs:sv_osi]
 mov [V_OSI],ax
 ret

; DI = GState: Ursprung des Fensters auf 0,0; Groesse -> vw, vh
win_bounds:
 mov [cs:gstate],di
 push di
 KCALL 440                       ; GrGetWinBounds
 pop di
 push ax
 push bx
 push cx
 push dx
 mov si,ax
 or si,bx
 jz .not
 mov dx,ax
 xor cx,cx
 xor ax,ax
 push di
 KCALL 310                       ; GrApplyTranslation
 pop di
.not:
 pop dx
 pop cx
 pop bx
 pop ax
 sub cx,ax
 sub dx,bx
 inc cx
 inc dx
 mov [cs:vw],cx
 mov [cs:vh],dx
 ret

; ---------------------------------------------------------------- fuer C
; Funktionen aus geos.h, __cdecl. KENTER rettet alles, was der Kernel
; veraendern koennte; der erste Parameter liegt danach bei A1.
%macro KENTER 0
 push bp
 mov bp,sp
 push bx
 push cx
 push dx
 push si
 push di
 push ds
 push es
%endmacro
%macro KLEAVE 0
 pop es
 pop ds
 pop di
 pop si
 pop dx
 pop cx
 pop bx
 pop bp
 ret
%endmacro
%define A1 [bp+4]
%define A2 [bp+6]
%define A3 [bp+8]
%define A4 [bp+10]

global _KAreaColor
_KAreaColor:
 KENTER
 mov al,A1
 xor ah,ah
 mov di,[cs:gstate]
 KCALL 355                       ; GrSetAreaColor
 KLEAVE

global _KTextColor
_KTextColor:
 KENTER
 mov al,A1
 xor ah,ah
 mov di,[cs:gstate]
 KCALL 359                       ; GrSetTextColor
 KLEAVE

global _KFillRect
_KFillRect:
 KENTER
 mov ax,A1
 mov bx,A2
 mov cx,A3
 mov dx,A4
 mov di,[cs:gstate]
 KCALL 336                       ; GrFillRect
 KLEAVE

global _KSetFont
_KSetFont:
 KENTER
 mov dx,A1
 xor ah,ah
 mov cx,FONT_BERK
 mov di,[cs:gstate]
 push di
 KCALL 366                       ; GrSetFont
 pop di
 xor al,al
 mov ah,0xff
 KCALL 362                       ; GrSetTextStyle: alles aus
 KLEAVE

global _KDrawText
_KDrawText:
 KENTER
 mov ax,A1
 mov bx,A2
 mov si,A3
 mov cx,A4
 mov di,[cs:gstate]
 KCALL 330                       ; GrDrawText
 KLEAVE

global _KDrawBitmap
_KDrawBitmap:
 KENTER
 mov ax,A1
 mov bx,A2
 mov ds,A3
 xor si,si
 xor dx,dx
 xor cx,cx
 mov di,[cs:gstate]
 KCALL 326                       ; GrDrawBitmap
 KLEAVE

; Speicherblock mit A1 Bytes, mit Nullen gefuellt. Er darf verschoben, aber
; nicht ausgelagert werden: So kommt sein Inhalt nie auf die Platte.
; AX = Handle, 0 = keiner frei
global _KAlloc
_KAlloc:
 KENTER
 mov ax,A1
 mov cx,0x8000                   ; HAF_ZERO_INIT
 KCALL 0                         ; MemAlloc
 mov ax,bx
 jnc .r
 xor ax,ax
.r:
 KLEAVE

global _KFree
_KFree:
 KENTER
 mov bx,A1
 KCALL 2                         ; MemFree
 KLEAVE

global _KLock
_KLock:
 KENTER
 mov bx,A1
 KCALL 5                         ; MemLock -> AX = Segment
 KLEAVE

global _KUnlock
_KUnlock:
 KENTER
 mov bx,A1
 KCALL 6                         ; MemUnlock
 KLEAVE

; ------------------------------------------------ Zwischenablage
; Kopieren: g1clip.inc, dieselbe wie in Rechner, GeoZeit und Translator
%macro LC 2
 LIBCALL %1,%2
%endmacro
%include "g1clip.inc"

global _KCopyText
_KCopyText:
 KENTER
 mov si,A1
 mov cx,A2
 mov dx,clip_name
 call g1_clip_text
 KLEAVE

; Einfuegen: Text aus der Zwischenablage nach A1, hoechstens A2 Zeichen.
; AX = Anzahl, 0 = dort liegt kein Text. Einspruenge der Bibliothek ui:
;   128  ClipboardQueryItem     BP = 0, ES:DI = Platz fuer 10 Formate
;                               -> BX:AX = Datei:Eintrag (AX = 0: leer)
;   129  ClipboardRequestItemFormat  BX:AX, CX = Format (0 = Text)
;                               -> AX = VM-Block (0 = gibt es nicht)
;   130  ClipboardDoneWithItem  BX:AX
; Der Text steht im LMem-Block im Chunk, den das Wort bei 10h nennt.
; 398/399 setzen und lesen die VM-Datei, mit der VMLock arbeitet.
global _KPasteText
_KPasteText:
 KENTER
 mov word [clip_n],0
 mov di,clip_fmt
 push bp
 xor bp,bp
 LIBCALL LIB_UI,128
 pop bp
 mov [cs:clip_file],bx
 mov [cs:clip_item],ax
 or ax,ax
 jz .r
 xor cx,cx
 xor dx,dx
 push bp
 LIBCALL LIB_UI,129
 pop bp
 or ax,ax
 jz .done
 KCALL 399
 push bx                         ; bisherige Datei
 mov bx,[cs:clip_file]
 KCALL 398
 push bp
 KCALL 390                       ; VMLock -> AX = Segment, BP = Handle
 mov dx,bp
 pop bp
 mov ds,ax
 push cs
 pop es
 mov si,[0x10]
 or si,si
 jz .un
 mov si,[si]
 cmp si,0xffff                   ; leerer Chunk
 je .un
 mov cx,[si-2]
 sub cx,2
 jbe .un
 cmp cx,A2
 jbe .fit
 mov cx,A2
.fit:
 mov [cs:clip_n],cx
 mov di,A1
 cld
 rep movsb
.un:
 push bp
 mov bp,dx
 KCALL 391                       ; VMUnlock
 pop bp
 pop bx
 KCALL 398
.done:
 mov bx,[cs:clip_file]
 mov ax,[cs:clip_item]
 LIBCALL LIB_UI,130
.r:
 mov ax,[cs:clip_n]
 KLEAVE
segment _DATA
%ifdef ENGLISH
clip_name: db 'Password Vault',0
%else
clip_name: db 'Passwort-Tresor',0
%endif
segment _BSS
clip_n:    resw 1
clip_file: resw 1
clip_item: resw 1
clip_fmt:  resw 10
segment _TEXT

; ------------------------------------------------ Dateien
; word KOpen(const char *dir, const char *name, word create): Datei im Ordner
; GEOWORKS\dir oeffnen oder neu anlegen. AX = Dateihandle, 0 = ging nicht.
; Danach gilt wieder der bisherige Ordner.
go_dir:                          ; BP wie in KENTER
 KCALL 73                        ; FilePushDir
 mov ax,0
 KCALL 76                        ; FileSetStandardPath: GEOWORKS
 push cs
 pop ds
 mov bx,0
 mov dx,A1
 KCALL 51                        ; FileSetCurrentPath
 push cs
 pop ds
 ret

global _KOpen
_KOpen:
 KENTER
 push bp
 call go_dir
 pop bp
 push bp
 mov dx,A2
 cmp word A3,0
 jne .new
 mov al,0xc0                     ; lesen
 KCALL 52                        ; FileOpen
 jmp .o
.new:
 xor ah,ah                       ; neu; eine alte wird auf 0 Bytes gekuerzt. Mit
                                 ; AH = 1 bliebe hinten ein Rest von ihr stehen
 mov al,0xc1                     ; schreiben
 mov cx,0
 KCALL 53                        ; FileCreate
.o:
 jnc .ok
 xor ax,ax
.ok:
 push ax
 KCALL 74                        ; FilePopDir
 pop ax
 pop bp
 KLEAVE

global _KDelete
_KDelete:
 KENTER
 push bp
 call go_dir
 pop bp
 push bp
 mov dx,A2
 KCALL 56                        ; FileDelete
 KCALL 74                        ; FilePopDir
 pop bp
 KLEAVE

; word KRead(word fh, void *buf, word n): AX = gelesene Bytes
global _KRead
_KRead:
 KENTER
 push bp
 mov bx,A1
 mov dx,A2
 mov cx,A3
 mov al,0
 KCALL 58                        ; FileRead -> CX, wenn es weniger waren
 pop bp
 mov ax,cx
 jnc .r
 cmp ax,A3
 jb .r
 xor ax,ax                       ; Fehler
.r:
 KLEAVE

; word KWrite(word fh, const void *buf, word n): AX = 1, wenn alles geschrieben ist
global _KWrite
_KWrite:
 KENTER
 push bp
 mov bx,A1
 mov dx,A2
 mov cx,A3
 mov al,0
 KCALL 59                        ; FileWrite
 pop bp
 mov ax,0
 jc .r
 inc ax
.r:
 KLEAVE

; word KClose(word fh): AX = 1, wenn das Schliessen geklappt hat
global _KClose
_KClose:
 KENTER
 push bp
 mov bx,A1
 mov ax,0
 KCALL 54                        ; FileClose
 pop bp
 mov ax,0
 jc .r
 inc ax
.r:
 KLEAVE

; dword KSize(word fh): Laenge; danach steht die Datei wieder am Anfang
global _KSize
_KSize:
 push bp
 mov bp,sp
 push bx
 push cx
 push si
 push di
 push ds
 push es
 push bp
 mov bx,A1
 xor cx,cx
 xor dx,dx
 mov al,2
 KCALL 60                        ; FilePos vom Ende -> DX:AX
 pop bp
 push ax
 push dx
 push bp
 mov bx,A1
 xor cx,cx
 xor dx,dx
 mov al,0
 KCALL 60                        ; ... und zurueck
 pop bp
 pop dx
 pop ax
 pop es
 pop ds
 pop di
 pop si
 pop cx
 pop bx
 pop bp
 ret

; word KFind(word next): naechste Datei DOCUMENT\*.TRS. AX = 0: keine mehr.
; Die Suche macht DOS selbst (4Eh, 4Fh). Sein Merkzettel, die DTA, liegt so
; lange in dirEntry; danach gilt wieder die von GEOS.
global _KFind
_KFind:
 KENTER
 KCALL 73                        ; FilePushDir
 mov ax,0
 KCALL 76                        ; FileSetStandardPath
 push cs
 pop ds
 mov ah,0x2f
 int 0x21
 push es
 push bx
 mov dx,_dirEntry
 mov ah,0x1a
 int 0x21
 mov ah,0x4f                     ; weitersuchen
 cmp word A1,0
 jne .go
 mov ah,0x4e                     ; oder anfangen
 xor cx,cx
 mov dx,findpat
.go:
 int 0x21
 mov ax,0
 jc .none
 inc ax
.none:
 mov si,ax
 pop dx
 pop ds
 mov ah,0x1a
 int 0x21
 push si
 KCALL 74                        ; FilePopDir
 pop ax
 KLEAVE

; void KToday(word *d): Jahr, Monat, Tag, dazu die Uhrzeit (fuer den Zufall)
global _KToday
_KToday:
 KENTER
 mov ah,0x2a
 int 0x21                        ; CX = Jahr, DH = Monat, DL = Tag
 mov bx,A1
 mov [cs:bx],cx
 xor ax,ax
 mov al,dh
 mov [cs:bx+2],ax
 mov al,dl
 mov [cs:bx+4],ax
 push bx
 mov ah,0x2c
 int 0x21                        ; CX, DX = Uhrzeit
 pop bx
 mov [cs:bx+6],cx
 mov [cs:bx+8],dx
 KLEAVE

; MSG_GEN_DISPLAY_SET_MAXIMIZED an das Hauptfenster; dieselbe Nachricht wie
; "Maximieren" im Fenstermenue von MOTIF.GEO
global _KMaximize
_KMaximize:
 KENTER
 mov ds,[cs:dgr]
 mov ax,0x41c2
 mov si,D_PRIM
 xor cx,cx
 mov dx,1                        ; VUM_NOW: sofort neu anordnen
 xor bp,bp
 push word [V_ODS]
 push word [V_OSI]
 call info_ui_call
 mov ds,[cs:dgr]
 pop word [V_OSI]
 pop word [V_ODS]
 KLEAVE

global _KTicks                   ; DX:AX = GEOS-Uhr, 60 je Sekunde
_KTicks:
 push bx
 push cx
 push si
 push di
 push es
 KCALL 186                       ; TimerGetCount -> BX:AX
 mov dx,bx
 pop es
 pop di
 pop si
 pop cx
 pop bx
 ret

; Stand des Zeitgeberbausteins: Zaehler 0 laeuft mit 1,19 MHz und ist bei
; einem Tastendruck praktisch zufaellig
global _KPit
_KPit:
 pushf
 cli                             ; der Kernel liest ihn auch
 mov al,0
 out 0x43,al                     ; Stand festhalten
 in al,0x40
 mov ah,al
 in al,0x40
 xchg al,ah
 popf
 ret

; void PackNibbles(byte far *p, word n)
global _PackNibbles
_PackNibbles:
 KENTER
 lds si,A1
 mov di,si
 push ds
 pop es
 mov dx,A3
 mov cl,4
 cld
 or dx,dx
 jz .r
.l:
 lodsw
 shl al,cl
 or al,ah
 stosb
 dec dx
 jnz .l
.r:
 KLEAVE

; ------------------------------------------------ Verschluesselung
%include "sha.inc"

; ---------------------------------------------------------------- 32 Bit
; Der Compiler ruft fuer long-Zahlen diese Hilfsfunktionen auf (sonst aus
; clibs.lib): DX:AX und CX:BX -> DX:AX, beim Teilen dazu Rest in CX:BX.
global __U4M
global __I4M
__U4M:
__I4M:
 push si
 push di
 mov si,ax                       ; si = a0, di = b0
 mov di,bx
 mov ax,dx
 mul di                          ; a1 * b0
 mov bx,ax
 mov ax,si
 mul cx                          ; a0 * b1
 add bx,ax
 mov ax,si
 mul di                          ; a0 * b0
 add dx,bx
 pop di
 pop si
 ret

global __U4D
__U4D:
 push si
 push di
 or cx,cx
 jnz .big
 mov si,ax                       ; Teiler passt in 16 Bit: zweimal DIV
 mov ax,dx
 xor dx,dx
 div bx
 mov di,ax
 mov ax,si
 div bx
 mov bx,dx                       ; Rest
 mov dx,di
 pop di
 pop si
 ret
.big:                            ; sonst Bit fuer Bit, das kommt kaum vor
 push bp
 mov si,bx                       ; CX:SI = Teiler
 xor bx,bx                       ; BP:BX = Rest
 xor bp,bp
 mov di,32
.b:
 shl ax,1
 rcl dx,1
 rcl bx,1
 rcl bp,1
 cmp bp,cx
 jb .n
 ja .s
 cmp bx,si
 jb .n
.s:
 sub bx,si
 sbb bp,cx
 inc ax
.n:
 dec di
 jnz .b
 mov cx,bp
 pop bp
 pop di
 pop si
 ret

global __I4D
__I4D:
 or dx,dx
 js .an
 or cx,cx
 jns __U4D
 neg cx                          ; a >= 0, b < 0
 neg bx
 sbb cx,0
 call __U4D
.nq:
 neg dx
 neg ax
 sbb dx,0
 ret
.an:
 neg dx
 neg ax
 sbb dx,0
 or cx,cx
 js .both
 call __U4D                      ; a < 0, b >= 0
 call .nr
 jmp .nq
.both:
 neg cx
 neg bx
 sbb cx,0
 call __U4D
.nr:                             ; Rest hat das Vorzeichen von a
 neg cx
 neg bx
 sbb cx,0
 ret

; ---------------------------------------------------------------- Daten
segment CONST
rel_end:
segment _DATA
findpat:   db 'DOCUMENT\*.TRS',0
inited:    db 0                      ; das Programm ist eingerichtet
running:   db 0                      ; der Tick laeuft
closing:   db 0                      ; das Programm wird beendet
 align 2
dgr:       dw 0                      ; Segment der Prozessdaten
gstate:    dw 0
vw:        dw 0
vh:        dw 0
sv_ods:    dw 0
sv_osi:    dw 0
global _dirEntry
_dirEntry: times 44 db 0
segment CONST
global _bw10
global _bw12
global _bw14
global _bw18
%include "berkwidth.inc"
%include "logo.inc"
