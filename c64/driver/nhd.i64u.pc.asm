; C64 OS network hardware driver for the USB port of the IDE64 V4.1 and V4.2.
; The connection is made by ideserv on the PC, see idesrv/src/NETWORK.md.
; 64tass source, build with build.sh.
;
; There is no interrupt on this port, so everything happens in pollget, which
; the C64 OS main loop calls all the time, and in dataput when the transmit
; buffer is full. The port is shared with IDEDOS. So none of this may be
; called from an interrupt, as that could be in the middle of a disk access.
;
; Relocation: the C64 OS loader changes EVERY byte which is in the page range
; of the driver, not only addresses. The origin is one where no other byte has
; such a value. build.sh checks this.

         .weak
origin   = $7a00
         .endweak
         *= origin

         .enc "ascii"           ;what modems speak, no PETSCII
         .cdef " ~", 32

; C64 OS, from the SDK
jiffylo  = $a2
ptr      = $63                  ;the same are used by other nhd drivers
sptr     = $61
crc      = $97                  ;temporary, nothing to keep between calls
raw_rts  = $02b2
initextern = $02fc
mapsys   = 1
lmem     = $fe
pgfree_  = $0f
pgalloc_ = $15

; IDE64 USB port
usbdata  = $de5d
usbstat  = $de5e                ;bit 6: nothing to read, bit 7: can't write

; ideserv requests and connection states
c_hello  = 0
c_open   = 1
c_close  = 2
c_xchg   = 3
s_open   = 1
s_busy   = 2

; our state
offline  = 0
dialing  = 1
online   = 2

; modem style result codes for network.lib
r_ok     = "0"
r_conn   = "1"
r_lost   = "3"
r_fail   = "4"

busypoll = 1                    ;jiffies between polls just after some data
idlepoll = 6                    ;and when nothing happens

linkjt   jmp link
         jmp unlink
         jmp sethand
         jmp pollget
         jmp dataget
         jmp dataput
         jmp setrate
         jmp ssidstat
         jmp opensock
         jmp raw_rts            ;nhdpause: no interrupt to pause
         jmp carrier            ;nhdresum

; ---------------------------------------------------------------------------
; Must stay in the first page, the loader needs it there

link     ldx #<extern
         ldy #>extern
         jsr initextern
         jsr getpage
         sty rxput+2
         sty rxget+2
         sty rxmsg+2
         jsr getpage
         sty txget+2
         sty txfrom+2
         sty txto+2
         sty txdest+2
         lda #<done             ;only once
         sta linkjt+1
done     rts
         .cerror (>done) != (>linkjt), "link must be in the first page"

getpage  lda #mapsys
         ldx #1
         jmp pgalloc

unlink   jsr hangup
         ldy rxget+2
         jsr +
         ldy txget+2
+        ldx #1
         jmp pgfree

; C=0: handler for command mode, C=1: for online mode. X/Y: address
sethand  bcc +
         stx dcdmode+1
         sty dcdmode+2
         bcs carrier
+        stx cmdmode+1
         sty cmdmode+2

; C=1 if online, keeps the registers
carrier  pha
         lda state
         cmp #online
         pla
         rts

; ---------------------------------------------------------------------------
; Called from the main loop: move data and hand it over

pollget  lda state
         beq deliver
         ldx #0                 ;only take data if there's room for it
         ldy rxpos
         cpy rxcnt
         bne +
         cmp #online
         bne +
         dex
+        lda txcnt
         bne ready              ;something to send
         cpy rxcnt
         bne deliver
         lda jiffylo
         sec
         sbc lastpoll
         cmp interval
         bcc deliver
ready    jsr exchange
deliver  lda rxpos
         cmp rxcnt
         beq nodata
         jsr carrier
         bcc cmdmode
dcdmode  jmp raw_rts
cmdmode  jmp raw_rts
nodata   rts

; C=0: byte in A, C=1: nothing there. Keeps X, Y and in the latter case A
dataget  stx getx
         ldx rxpos
         cpx rxcnt
         beq +
rxget    lda $ff00,x
         inc rxpos
         clc
+        ldx getx
         rts

; Send A, keeps all registers. Dropped if not online
dataput  pha
         stx putx
         sty puty
         lda #0
         sta patience
-        jsr carrier
         bcc putdone
         ldx txcnt
         cpx #255
         bcc putroom
         ldx #0                 ;full, there might be unread data
         jsr exchange
         dec patience
         bne -
         lda #r_lost            ;about 2 seconds without progress
         jsr lost
         bne putdone            ;always
putroom  pla
         pha
         jsr addchar
putdone  ldx putx
         ldy puty
         pla
         clc
         rts

; ---------------------------------------------------------------------------
; Modem functions

; There's no speed to set, but this is where missing hardware is noticed
setrate  jsr carrier
         bcs isonline
         ldx #0
         txa                    ;c_hello, the transmit buffer is empty
         jsr request1
         lda #1                 ;error code for no answer
         rts
isonline lda #0                 ;error code, C=1
         rts

; C=0: ask for the network name, C=1: join it. Always works as there's none
ssidstat php
         jsr carrier
         bcs +
         plp
         lda #r_ok
         bcs answer0
         ldx #size(name)-1
-        lda name,x
         jsr store
         dex
         bpl -
         lda #size(name)
         sta rxcnt
         clc
         rts
+        plp
         sec
         bcs isonline

name     .text "IDE64 PCLink", 13, r_ok, 13

; C=0: open connection to X/Y -> host, port pointers. C=1: close it
opensock bcs doclose
         jsr carrier
         bcc +
         rts
+        stx ptr
         sty ptr+1
         jsr hangup             ;in case it's still trying
         ldy #0
         jsr addtext
         lda #":"
         jsr addchar
         ldy #2
         jsr addtext
         lda #c_open
         ldx #0
         jsr command
         lda #dialing
         sta state
         jsr newstate
         clc
         rts

;already closed
closed   sec
         rts

doclose  lda state
         beq closed
         ldx #0                 ;the last words
         jsr exchange
         jsr hangup
         lda #r_ok
answer0  jsr answer
         clc
         rts

; add string at (ptr),y to the transmit buffer
addtext  lda (ptr),y
         sta sptr
         iny
         lda (ptr),y
         sta sptr+1
         ldy #0
-        lda (sptr),y
         beq +
         jsr addchar
         iny
         cpy #100
         bcc -
+        rts

addchar  ldx txcnt
txdest   sta $ff00,x
         inc txcnt
         rts

; close if not offline
hangup   lda #0
         sta txcnt
         lda state
         beq +
         lda #offline
         sta state
         ldx #0
         lda #c_close
         jsr command
+        rts

; request, nothing left in transmit buffer after
command  jsr request
         ldy #0
         sty txcnt
         rts

; ---------------------------------------------------------------------------
; Send what we have and get up to X bytes. May only be used if not offline.

exchange lda #c_xchg
         jsr request
         bcs newstate
         lda jiffylo
         sta lastpoll
         lda header+3
         beq +                  ;the receive buffer was not touched
         ldy #0
         sty rxpos
         lda count
         sta rxcnt

+        lda txcnt              ;remove the part which was sent
         sec
         sbc sent
         sta txcnt
         beq +
         ldx sent
         beq +
         ldy #0
txfrom   lda $ff00,x
txto     sta $ff00,y
         inx
         iny
         cpy txcnt
         bne txfrom

+        lda count              ;poll at once if there was something, then
         ora sent               ;slower
         beq +
         lda #0
         sta quiet
         beq setint
+        lda quiet
         cmp #60
         bcs +
         inc quiet
         lda #busypoll
         .byte $2c
+        lda #idlepoll
setint   sta interval
         clc

; Act on the connection state in the reply. C=1: there was none
newstate bcs failed
         lda status
         cmp #$80+s_busy
         beq waiting
         cmp #$80+s_open
         bne failed
         lda state
         cmp #online
         beq +
         lda #online
         sta state
         lda #r_conn
         jmp answer
waiting  lda #idlepoll
         sta interval
+        rts
failed   lda state
         cmp #online
         lda #r_fail
         bcc lost
         lda #r_lost

lost     ldx #offline
         stx state
         stx txcnt

; put CR, A, CR into the receive buffer
answer   ldx #1
         jsr store
         dex
         jsr storecr
         ldx #2
         stx rxcnt
         inc rxcnt
storecr  lda #13
store
rxmsg    sta $ff00,x
         ldy #0
         sty rxpos
         iny                    ;Z=0
         rts

; ---------------------------------------------------------------------------
; One request and its reply. A: command, X: most bytes to receive. The data is
; in the transmit buffer. C=1: no usable reply

request  ldy #2                 ;tries
         .byte $2c
request1 ldy #1
         sty tries
         sta header+1
         stx header+3
         lda txcnt
         sta header+4
         inc header+2           ;sequence number, not 0
         bne +
         inc header+2
+        lda $01
         pha
         and #3                 ;make sure there's I/O, change nothing else
         bne +
         inc $01
+        lda $01
         ora #4
         sta $01
-        bit usbstat
         bvs +
         jsr drain              ;leftovers
+        jsr transfer
         bcc +
         jsr drain
         dec tries
         bne -
         sec
+        pla
         sta $01
         rts

; throw away everything until it's silent for some time
drain    jsr cleartmo
         ldx #0
-        jsr waittmo            ;don't get stuck without the hardware
         bcs drained
         bit usbstat
         bvs +
         lda usbdata
         ldx #0
+        ldy #10
-        dey
         bne -
         dex
         bne --
drained  rts

transfer ldx #0
         stx crc
-        lda header,x
         jsr putcrc
         bcs tfail
         inx
         cpx #5
         bne -
         ldx #0
-        cpx txcnt
         beq +
txget    lda $ff00,x
         jsr putcrc
         bcs tfail
         inx
         bne -
+        lda crc
         jsr usbput
         bcs tfail
         lda #$5a
         jsr usbput
         bcs tfail

         ldx #0
         stx crc
-        jsr getcrc
         bcs tfail
         sta status,x
         inx
         cpx #3
         bne -
         lda header+3
         cmp count              ;more than asked for?
         bcc tbad
         ldx #0
-        cpx count
         beq +
         jsr getcrc
         bcs tfail
rxput    sta $ff00,x
         inx
         bne -
+        jsr getcrc             ;including the CRC gives 0
         bcs tfail
         lda crc
         bne tbad
         jsr usbget
         bcs tfail
         cmp #$5a
         beq tgood
tbad     sec
tfail    rts
tgood    clc
         rts

; send A and add to CRC, keeps X. C=1: timeout
putcrc   jsr addcrc
usbput   bit usbstat
         bpl +
         jsr cleartmo
-        bit usbstat
         bpl +
         jsr waittmo
         bcc -
         rts
+        sta usbdata
         clc
         rts

; receive to A and add to CRC, keeps X. C=1: timeout
getcrc   jsr usbget
         bcs +

; CRC-8, polynomial $8c reflected, 4 bits at once. Keeps A, X and C
addcrc   pha
         php
         eor crc
         pha
         and #15
         tay
         lda crclow,y
         sta crc
         pla
         lsr a
         lsr a
         lsr a
         lsr a
         tay
         lda crchigh,y
         eor crc
         sta crc
         plp
         pla
+        rts

usbget   bit usbstat
         bvc +
         jsr cleartmo
-        bit usbstat
         bvc +
         jsr waittmo
         bcc -
         rts
+        lda usbdata
         clc
         rts

cleartmo ldy #0
         sty tmo
         sty tmo+1
         rts

; C=1 after about 2 seconds. Must be over 1, so that ideserv gives up first
waittmo  clc
         inc tmo
         bne +
         inc tmo+1
         bne +
         sec
+        rts

crcval   .function value
result   := value
         .for i := 0, i < 8, i += 1
result   := (result >> 1) ^ ((result & 1) * $8c)
         .next
         .endf result

crclow   .byte crcval(range(16))
crchigh  .byte crcval(range(0, 256, 16))

; ---------------------------------------------------------------------------

header   .byte $d8, 0, 0, 0, 0  ;$d8, command, sequence, most, length

status   .byte 0                ;reply: keep these together
sent     .byte 0
count    .byte 0

state    .byte offline
rxpos    .byte 0                ;empty if the same as rxcnt
rxcnt    .byte 0
txcnt    .byte 0
lastpoll .byte 0
interval .byte 0
quiet    .byte 0
tries    .byte 0
patience .byte 0
tmo      .word 0
getx     .byte 0
putx     .byte 0
puty     .byte 0

extern                          ;changed to jmp by initextern
pgfree   .byte lmem
         .word pgfree_
pgalloc  .byte lmem
         .word pgalloc_
         .byte $ff
