; usbtest - proves that user code can drive the IDE64 V4.1/V4.2 USB port
;           directly, in between normal IDEDOS PCLink file access.
;
; Needs only an unmodified ideserv 0.35. Load and RUN from BASIC.
;
;   64tass -a -o usbtest.prg usbtest.asm
;
; Tests
;   1 raw PCLink "status" exchange over USB
;   2 the same with BASIC+KERNAL ROM hidden and IRQs off (as C64 OS runs)
;   3 find the PCLink device number through IDEDOS
;   4 write an 8 KB file through IDEDOS, raw exchange between all blocks
;   5 read it back and verify, raw exchange between all blocks
;   6 round-trip time of a raw exchange
;   7 raw bulk read of the same file: contents and speed

; --- hardware -------------------------------------------------------
usbdata  = $de5d        ;FT245 data, read/write
usbstat  = $de5e        ;bit 6 set: nothing to read, bit 7 set: can't write
idesig   = $de60        ;"IDE"

; --- KERNAL / BASIC -------------------------------------------------
readst   = $ffb7
setlfs   = $ffba
setnam   = $ffbd
open     = $ffc0
close    = $ffc3
chkin    = $ffc6
chkout   = $ffc9
clrchn   = $ffcc
chrin    = $ffcf
chrout   = $ffd2
linprt   = $bdcd        ;print X/A as decimal
jiffy    = $a0          ;a0 hi, a1 mid, a2 lo

blocks   = 32           ;256-byte blocks in the test file
passes   = 4            ;bulk read repeats
sectors  = blocks/2     ;512-byte sectors in the test file

; --- zero page (free for BASIC programs) ----------------------------
ptr      = $fb          ;2
tmo      = $fd          ;2 timeout counter
crc      = $f7
tmp      = $f8
sx       = $f9
blk      = $fa
cnt      = $02

*        = $0801
         .word (+), 2026
         .null $9e, format("%d", start)
+        .word 0

start    lda #<m_title
         ldy #>m_title
         jsr print
         lda #0
         sta errors

         ldx #2
-        lda idesig,x
         cmp t_ide,x
         bne noide
         dex
         bpl -
         bmi test1
noide    lda #<m_noide
         ldy #>m_noide
         jmp print

; --- 1: raw exchange, normal memory map -----------------------------
test1    lda #<m_t1
         ldy #>m_t1
         jsr print
         jsr drain
         ldx #0
         jsr rawstat
         bcc t1ok
         jsr recover            ;first try may meet stale bytes
         ldx #0
         jsr rawstat
         bcc t1ok
         jsr pfail
         lda #<m_noserv
         ldy #>m_noserv
         jmp print
t1ok     jsr pok

; --- 2: ROMs hidden, IRQs off ---------------------------------------
         lda #<m_t2
         ldy #>m_t2
         jsr print
         sei
         lda $01
         pha
         and #$f8
         ora #$05
         sta $01
         ldx #0
         stx blk
-        ldx blk                ;all padding lengths 0-249
         jsr rawstat
         bcs +
         inc blk
         lda blk
         cmp #250
         bcc -
         clc
+        pla
         sta $01
         cli
         jsr result

; --- 3: find the PCLink device --------------------------------------
         lda #<m_t3
         ldy #>m_t3
         jsr print
         jsr finddev
         bcc +
         jsr pfail
         lda #<m_nodev
         ldy #>m_nodev
         jmp print
+        ldx dev
         lda #0
         jsr linprt
         jsr newline

; --- 4: write through IDEDOS ----------------------------------------
         lda #<m_t4
         ldy #>m_t4
         jsr print
         lda #0
         sta badraw
         ldx #<n_write
         ldy #>n_write
         lda #n_write_e-n_write
         jsr openfile
         bcs t4bad
         lda #0
         sta blk
t4block  ldx #2
         jsr chkout
         bcs t4bad
         ldy #0
-        tya
         eor blk
         jsr chrout             ;preserves Y
         iny
         bne -
         jsr clrchn
         jsr mixed
         inc blk
         lda blk
         cmp #blocks
         bcc t4block
         jsr closefile
         lda badraw
         cmp #1                 ;C=1 if any raw exchange failed
         jsr result
         jmp test5
t4bad    jsr closefile
         sec
         jsr result

; --- 5: read back through IDEDOS ------------------------------------
test5    lda #<m_t5
         ldy #>m_t5
         jsr print
         lda #0
         sta badraw
         sta baddat
         ldx #<n_read
         ldy #>n_read
         lda #n_read_e-n_read
         jsr openfile
         bcs t5bad
         lda #0
         sta blk
t5block  ldx #2
         jsr chkin
         bcs t5bad
         ldy #0
-        jsr chrin
         sta tmp
         tya
         eor blk
         cmp tmp
         beq +
         inc baddat
         bne +
         dec baddat             ;stick at 255
+        iny
         bne -
         jsr clrchn
         jsr mixed
         inc blk
         lda blk
         cmp #blocks
         bcc t5block
         jsr closefile
         lda badraw
         ora baddat
         cmp #1
         jsr result
         jmp test6
t5bad    jsr closefile
         sec
         jsr result

; --- 6: round trip --------------------------------------------------
test6    lda #<m_t6
         ldy #>m_t6
         jsr print
         lda #0
         sta blk
         jsr timer0
-        ldx #0
         jsr rawstat
         bcs t6bad
         inc blk
         bne -                  ;256 exchanges
         jsr timer1
         ;tenths of ms per exchange = jiffies*166.7/256
         ldy #0
         sty prod
         sty prod+1
         sty prod+2
         ldx #167
-        clc
         lda prod
         adc time
         sta prod
         lda prod+1
         adc time+1
         sta prod+1
         bcc +
         inc prod+2
+        dex
         bne -
         ldx prod+1             ;/256
         lda prod+2
         jsr tenths
         lda #<m_ms
         ldy #>m_ms
         jsr print
         jmp test7
t6bad    jsr recover
         sec
         jsr result

; --- 7: raw bulk read -----------------------------------------------
test7    lda #<m_t7
         ldy #>m_t7
         jsr print
         jsr rawopen
         bcs t7bad
         lda #passes
         sta cnt
         jsr timer0
-        jsr rawread
         bcs t7bad
         dec cnt
         bne -
         jsr timer1
         jsr rawclose
         bcs t7bad
         ;tenths of KB/s = 10*60*KB/jiffies
         jsr speed
         jsr tenths
         lda #<m_kbs
         ldy #>m_kbs
         jsr print
         jmp finish
t7bad    jsr recover
         sec
         jsr result

finish   jsr scratch
         lda errors
         bne +
         lda #<m_pass
         ldy #>m_pass
         jmp print
+        lda #<m_failed
         ldy #>m_failed
         jmp print

; ====================================================================
; Raw USB. All return C=1 on timeout or error. No ROM calls in here.
; ====================================================================

; send A, keeps A,X,Y. Gives up after about a second.
usbput   bit usbstat
         bmi +
         sta usbdata
         clc
         rts
+        pha
         lda #0
         sta tmo
         sta tmo+1
-        bit usbstat
         bpl +
         inc tmo
         bne -
         inc tmo+1
         bne -
         pla
         sec
         rts
+        pla
         sta usbdata
         clc
         rts

; receive to A, keeps X,Y
usbget   bit usbstat
         bvs +
         lda usbdata
         clc
         rts
+        lda #0
         sta tmo
         sta tmo+1
-        bit usbstat
         bvc +
         inc tmo
         bne -
         inc tmo+1
         bne -
         sec
         rts
+        lda usbdata
         clc
         rts

; same, also updating the CRC
putcrc   sta tmp
         stx sx
         eor crc
         tax
         lda crctab,x
         sta crc
         ldx sx
         lda tmp
         jmp usbput

getcrc   jsr usbget
         bcs +
         sta tmp
         stx sx
         eor crc
         tax
         lda crctab,x
         sta crc
         ldx sx
         lda tmp
         clc
+        rts

; end of request: CRC and $5a
puttail  lda crc
         jsr usbput
         bcs +
         lda #$5a
         jmp usbput
+        rts

; end of reply: CRC and $5a must match
gettail  jsr getcrc             ;CRC over data plus CRC gives 0
         bcs +
         lda crc
         bne tailbad
         jsr usbget
         bcs +
         cmp #$5a
         bne tailbad
         clc
+        rts
tailbad  sec
         rts

; "UI" on the command channel with X padding bytes; checks the answer
rawstat  stx pad
         lda #0
         sta crc
         lda #$c9               ;'I' + CRC: command + status
         jsr putcrc
         bcs rsx
         lda #$6f
         jsr putcrc
         bcs rsx
         lda #"u"
         jsr putcrc
         bcs rsx
         lda #"i"
         jsr putcrc
         bcs rsx
         ldy pad
         beq +
-        tya                    ;1-249, so never zero; includes $5a
         jsr putcrc
         bcs rsx
         dey
         bne -
+        lda #0
         jsr putcrc
         bcs rsx
         jsr puttail
         bcs rsx
         lda #0
         sta crc
         jsr getcrc             ;length
         bcs rsx
         cmp #t_id_e-t_id
         bcc tailbad
         sta pad
         ldy #0
-        jsr getcrc
         bcs rsx
         sta reply,y
         iny
         cpy pad
         bne -
         jsr gettail
         bcs rsx
         jsr chkid
         bcs tailbad
rsx      rts

; C=0 if the reply is from ideserv, with or without its -I option
chkid    ldy #t_id_e-t_id-1
-        lda reply,y
         cmp t_id,y
         bne +
         dey
         bpl -
         clc
         rts
+        ldy #t_id_e-t_id-1
-        lda reply,y
         cmp t_hid,y
         bne +
         dey
         bpl -
         clc
         rts
+        sec
         rts

; open the test file on server channel 14 (IDEDOS does not use it here)
rawopen  lda #0
         sta crc
         lda #$ce               ;'N' + CRC
         jsr putcrc
         bcs rox
         lda #$6e
         jsr putcrc
         bcs rox
         ldy #0
-        lda n_read,y
         jsr putcrc
         bcs rox
         iny
         cpy #n_read_e-n_read
         bne -
         lda #0
         jsr putcrc
         bcs rox
         jsr puttail
         bcs rox
         lda #0
         sta crc
         ldy #0
-        jsr getcrc             ;status, mode, length (4)
         bcs rox
         sta reply,y
         iny
         cpy #6
         bne -
         jsr gettail
         bcs rox
         lda reply
         cmp #$80
         bne robad
         lda reply+3            ;length must be 8 KB
         cmp #blocks
         bne robad
         clc
rox      rts
robad    sec
         rts

; read and verify the whole file in one request
rawread  ldy #0
         sty crc
         sty blk
-        lda r_read,y
         jsr putcrc
         bcs rox
         iny
         cpy #6
         bne -
         jsr puttail
         bcs rox
         lda #0
         sta crc
         jsr getcrc
         bcs rox
         cmp #$80
         bne robad
         jsr gettail
         bcs rox
rrsect   lda #0
         sta crc
         jsr rrhalf
         bcs rox
         jsr rrhalf
         bcs rox
         jsr getcrc             ;sector status
         bcs rox
         cmp #$80
         bne robad
         jsr gettail
         bcs rox
         lda blk
         cmp #blocks
         bcc rrsect
         clc
         rts

rrhalf   ldy #0
-        jsr getcrc
         bcs +
         sta tmp
         tya
         eor blk
         cmp tmp
         bne robad
         iny
         bne -
         inc blk
         clc
+        rts

rawclose ldy #0
         sty crc
-        lda r_close,y
         jsr putcrc
         bcs +
         iny
         cpy #6
         bne -
         jsr puttail
         bcs +
         lda #0
         sta crc
         jsr getcrc
         bcs +
         jmp gettail
+        rts

; throw away pending input
drain    ldx #0
-        bit usbstat
         bvs +
         lda usbdata
         ldx #0
         beq -
+        dex
         bne -
         rts

; after an error: ideserv drops a broken request after one second
recover  lda #0
         sta badcnt
-        jsr drain
         ldx #0
         ldy #0
-        dex
         bne -
         dey
         bne -
         inc badcnt
         lda badcnt
         cmp #8                 ;about 2.6 s
         bne --
         rts

; raw exchange between file blocks; the length varies with the block
mixed    lda blk
         asl a
         asl a
         asl a
         tax                    ;0-248
         jsr rawstat
         bcc +
         inc badraw
         jsr recover
+        rts

; ====================================================================
; IDEDOS side
; ====================================================================

; look for ideserv's signature on devices 8-30
finddev  lda #8
         sta dev
fdloop   lda #2
         ldx #<t_ui
         ldy #>t_ui
         jsr setnam
         lda #15
         ldx dev
         ldy #15
         jsr setlfs
         jsr open
         bcs fdnext
         ldx #15
         jsr chkin
         bcs fdnext
         ldy #0
-        jsr chrin
         sta reply,y
         iny
         jsr readst
         bne +
         cpy #40
         bne -
+        cpy #t_id_e-t_id
         bcc fdnext
         jsr chkid
         bcs fdnext
         jsr fdclose
         clc
         rts
fdnext   jsr fdclose
         inc dev
         lda dev
         cmp #31
         bcc fdloop
         rts
fdclose  jsr clrchn
         lda #15
         jmp close

; open file 2 with name X/Y length A; C=1 on error
openfile jsr setnam
         lda #2
         ldx dev
         ldy #2
         jsr setlfs
         jsr open
         bcs +
         jsr readst
         cmp #1
+        rts

closefile jsr clrchn
         lda #2
         jmp close

; delete the test file
scratch  lda #n_scr_e-n_scr
         ldx #<n_scr
         ldy #>n_scr
         jsr setnam
         lda #15
         ldx dev
         ldy #15
         jsr setlfs
         jsr open
         lda #15
         jmp close

; ====================================================================
; Helpers
; ====================================================================

timer0   sei
         lda #0
         sta jiffy
         sta jiffy+1
         sta jiffy+2
         cli
         rts

timer1   sei
         lda jiffy+2
         ldx jiffy+1
         cli
         sta time
         stx time+1
         ora time+1
         bne +
         inc time               ;avoid dividing by zero
+        rts

; X/A = 10*60*KB/time
speed    ldx #0
         stx quot
         stx quot+1
         lda #<(600*passes*blocks/4)
         sta prod
         lda #>(600*passes*blocks/4)
         sta prod+1
-        sec
         lda prod
         sbc time
         tay
         lda prod+1
         sbc time+1
         bcc +
         sta prod+1
         sty prod
         inc quot
         bne -
         inc quot+1
         bne -
+        ldx quot
         lda quot+1
         rts

; print X/A as a number with one decimal
tenths   stx prod
         sta prod+1
         ldx #0
         stx quot
         stx quot+1
-        sec
         lda prod
         sbc #10
         tay
         lda prod+1
         sbc #0
         bcc +
         sta prod+1
         sty prod
         inc quot
         bne -
         inc quot+1
         bne -
+        ldx quot
         lda quot+1
         jsr linprt
         lda #"."
         jsr chrout
         lda prod
         ora #$30
         jmp chrout

result   bcs pfail
pok      lda #<m_ok
         ldy #>m_ok
         bne print
pfail    inc errors
         lda #<m_fail
         ldy #>m_fail
print    sta ptr
         sty ptr+1
         ldy #0
-        lda (ptr),y
         beq +
         jsr chrout
         iny
         bne -
+        rts
newline  lda #13
         jmp chrout

; --- data -----------------------------------------------------------
m_title  .null 13, "ide64 usb test", 13, 13
m_noide  .null "no ide64 found", 13
m_t1     .null "1 raw exchange      "
m_t2     .null "2 same, roms hidden "
m_t3     .null "3 pclink device     "
m_t4     .null "4 write + raw       "
m_t5     .null "5 read + raw        "
m_t6     .null "6 round trip        "
m_t7     .null "7 raw bulk read     "
m_ok     .null "ok", 13
m_fail   .null "failed", 13
m_ms     .null " ms", 13
m_kbs    .null " kb/s", 13
m_noserv .null 13, "no answer. is ideserv running?", 13
m_nodev  .null 13, "no device answers as ideserv.", 13, "set pclink in ide64 setup.", 13
m_pass   .null 13, "all passed", 13
m_failed .null 13, "some tests failed", 13

t_ide    .text "ide"
t_ui     .text "ui"
t_id     .text "73, ideserv"
t_id_e
t_hid    .text "00, ok,000,"    ;with -I, same length
n_write  .text "@:netusbtest,s,w"
n_write_e
n_read   .text "netusbtest,s,r"
n_read_e
n_scr    .text "s:netusbtest"
n_scr_e
r_read   .byte $c7, $6e, 0, 0, 0, sectors
r_close  .byte $c4, $6e, 0, blocks, 0, 0

         .align 256             ;CRC-8, same as ideserv's crc8.c
crctab   .for i = 0, i < 256, i += 1
c        .var i
         .for j = 0, j < 8, j += 1
c        .var ((c & 1) != 0) ? ((c >> 1) ^ $8c) : (c >> 1)
         .next
         .byte c
         .next

; --- variables ------------------------------------------------------
errors   .byte ?
badraw   .byte ?
baddat   .byte ?
badcnt   .byte ?
dev      .byte ?
pad      .byte ?
time     .word ?
prod     .fill 3
quot     .word ?
reply    .fill 256
