; Test of the network driver without C64 OS. Plays the part of network.lib and
; checks everything the driver does. Needs ideserv with -c 127.0.0.1:7001,
; 7002 and 7003, and c64/test/servers.py. Run by c64/test/drvtest.sh.
; 64tass source, build with build.sh. The driver is included, already
; relocated to $4000.

chrout   = $ffd2
setlfs   = $ffba
setnam   = $ffbd
open     = $ffc0
close    = $ffc3
chkin    = $ffc6
chkout   = $ffc9
clrchn   = $ffcc
chrin    = $ffcf
readst   = $ffb7

driver   = $4000
link     = driver
unlink   = driver+3
sethand  = driver+6
pollget  = driver+9
dataget  = driver+12
dataput  = driver+15
setrate  = driver+18
ssidstat = driver+21
opensock = driver+24
nhdpause = driver+27
nhdresum = driver+30

total    = 128                  ;pages of data to echo
txt      = $fb
sum      = $fd

         *= $0801
         .word +, 2026
         .null $9e, format("%d", start)
+        .word 0

start    lda #14
         jsr chrout
         lda #$60               ;the parts of C64 OS the driver uses
         sta $02b2
         lda #$4c
         sta $02fc
         lda #<initext
         sta $02fd
         lda #>initext
         sta $02fe
         lda $01
         and #$fe               ;like C64 OS: no BASIC, $a000 up is RAM
         sta $01

         jsr test
         .null "1 link"
         jsr link
         jsr link               ;second one must do nothing
         lda pages
         cmp #2
         jsr check

         jsr test
         .null "2 set rate"
         clc
         lda #7
         jsr setrate
         jsr checkc

         jsr test
         .null "3 network name"
         jsr sethands
         clc
         jsr ssidstat
         bcs +
         jsr waitcode
         cmp #"0"
         bne +
         lda reply+6
         cmp #$50               ;P of PCLink
+        jsr check

         jsr test
         .null "4 join"
         sec
         ldx #<sock1
         ldy #>sock1
         jsr ssidstat
         jsr waitcode
         cmp #"0"
         jsr check

         jsr test
         .null "5 refused address"
         ldx #<sockbad
         ldy #>sockbad
         jsr dial
         cmp #"4"
         jsr check

         jsr test
         .null "6 nobody listens"
         ldx #<sockno
         ldy #>sockno
         jsr dial
         cmp #"4"
         jsr check

         jsr test
         .null "7 open"
         ldx #<sock1
         ldy #>sock1
         jsr dial
         cmp #"1"
         bne +
         jsr nhdresum           ;C=1: online
         lda #0
         rol a
         cmp #1
+        jsr check

         jsr test
         .null "8 32 kb echo + file"
         jsr echo
         php
         jsr time
         plp
         jsr check

         jsr test
         .null "9 hang up"
         sec
         jsr opensock
         bcs +
         jsr waitcode
         cmp #"0"
         bne +
         jsr nhdresum
         lda #0
         rol a                  ;0: offline
+        jsr check

         jsr test
         .null "10 closed by server"
         ldx #<sock2
         ldy #>sock2
         jsr dial
         cmp #"1"
         bne +
         ldx #<count
         ldy #>count
         sec
         jsr sethand
         lda #0
         sta rxpage
         sta rxlow
         jsr waitcode
         cmp #"3"
         bne +
         lda rxpage             ;all 1024 bytes before it?
         cmp #4
         bne +
         lda rxlow
+        jsr check

         jsr test
         .null "11 stalled server"
         jsr sethands
         ldx #<sock3
         ldy #>sock3
         jsr dial
         cmp #"1"
         bne +
         lda #0
         sta $a2
         ldx #0                 ;never stops taking it, or gives up
-        txa
         jsr dataput
         inx
         bne -
         jsr nhdresum
         bcc gaveup
         lda $a1
         cmp #60                ;4 minutes
         bcc -
gaveup   jsr waitcode
         cmp #"3"
+        jsr check

         jsr test
         .null "12 unlink"
         ldx #<sock1
         ldy #>sock1
         jsr dial
         jsr unlink
         lda pages
         jsr check

         lda $01
         ora #1
         sta $01
         ldx #<t_ok
         ldy #>t_ok
         lda failed
         beq +
         ldx #<t_bad
         ldy #>t_bad
+        jsr print
         lda #0                 ;some time for the last picture
         sta $a2
-        lda $a2
         cmp #20
         bcc -
         lda failed             ;ends VICE with -debugcart
         sta $d7ff
         rts

t_ok     .null 13, "all passed", 13
t_bad    .null 13, "failed", 13

; open X/Y with the reply handlers set, returns the result code
dial     stx sockp+1
         sty sockp+3
         jsr sethands
sockp    ldx #0
         ldy #0
         clc
         jsr opensock
         lda #"!"
         bcs +
         jmp waitcode
+        rts

sethands ldx #<collect
         ldy #>collect
         clc
         jsr sethand
         ldx #<collect
         ldy #>collect
         sec
         jmp sethand

; wait for CR, digit, CR like network.lib does, at most 20 seconds
waitcode lda #0
         sta replen
         sta rcode
         sta $a2
         sta $a1
-        jsr pollget
         lda rcode
         bne +
         lda $a1
         cmp #5
         bcc -
         lda #"?"
+        rts

collect  ldx replen
-        jsr dataget
         bcs +
         sta reply,x
         inx
         cpx #40
         bcc -
+        stx replen
         cpx #2
         bcc +
         lda reply-1,x
         cmp #13
         bne +
         lda reply-2,x
         cpx #2
         beq iscode
         ldy reply-3,x
         cpy #13
         bne +
iscode   sta rcode
+        rts

count    jsr dataget            ;online handler: count only
         bcs +
         inc rxlow
         bne count
         inc rxpage
         bne count
+        rts

; Send pseudo random data, in packets of 260 bytes like cnp.lib. Not more than
; 4 KB may be on the way. A file on the server is written at the same time.
echo     lda #1
         ldx #8
         jsr openfile
         ldx #<echorx
         ldy #>echorx
         sec
         jsr sethand
         lda #0
         sta errors
         sta rxpage
         sta rxlow
         sta txpage
         sta txlow
         sta $a2
         sta $a1
         lda #$55
         sta txseed
         sta rxseed

echoloop jsr pollget
         jsr nhdresum           ;still online?
         bcs +
         jmp echobad
+
         lda txpage
         cmp #total
         bcs echowait           ;all sent
         sec
         sbc rxpage
         cmp #14
         bcs echowait
         lda #<260
         sta left
         lda #>260
         sta left+1
-        lda txseed
         jsr dataput
         jsr next
         sta txseed
         inc txlow
         bne +
         inc txpage
         lda txpage
         cmp #total
         beq echowait
+        lda left
         bne +
         dec left+1
+        dec left
         lda left
         ora left+1
         bne -
         ldx #1                 ;some bytes to the file
         jsr chkout
         ldy #50
-        tya
         jsr chrout
         dey
         bne -
         jsr clrchn
echowait lda $a1
         cmp #30                ;2 minutes
         bcs echobad
         lda errors
         bne echobad
         lda rxpage
         cmp #total
         bne echoloop
         lda $a1
         sta secs+1
         lda $a2
         sta secs

         lda #1                 ;check the file
         jsr close
         lda #0
         ldx #0
         jsr openfile
         ldx #1
         jsr chkin
         ldy #50
-        sty tmpy
         jsr chrin
         ldy tmpy
         cmp tmpy
         bne echobad
         dey
         bne +
         ldy #50
+        jsr readst
         and #$40
         beq -
         cpy #50
         bne echobad
         jsr closefil
         lda #0
         rts
echobad  jsr closefil
         lda #1
         rts

closefil jsr clrchn
         lda #1
         jsr close
         rts

echorx   jsr dataget
         bcs +
         cmp rxseed
         bne echoerr
         jsr next
         sta rxseed
         inc rxlow
         bne echorx
         inc rxpage
         jmp echorx
echoerr  inc errors
+        rts

next     asl a                  ;8 bit pseudo random sequence, never 0
         bcc +
         eor #$1d
+        rts

; X=8: create, X=0: read
openfile txa
         bne +
         lda #size(n_read)
         ldx #<n_read
         ldy #>n_read
         bne of2
+        lda #size(n_write)
         ldx #<n_write
         ldy #>n_write
of2      jsr setnam
         lda #1
         ldx $ba
         ldy #3
         jsr setlfs
         jmp open
n_write  .text "@:drvfile,s,w"
n_read   .text "drvfile,s,r"

; print the jiffies used
time     lda #32
         jsr chrout
         inc $01                ;BASIC needed
         lda secs+1
         ldx secs
         jsr $bdcd
         dec $01
         rts

         .enc "none"
; ---------------------------------------------------------------------------

initext  stx sum                ;entry: library, offset -> jmp
         sty sum+1
         ldy #0
-        lda (sum),y
         cmp #$ff
         beq +
         iny
         lda (sum),y            ;offset
         tax
         lda #<fakefree
         cpx #$0f
         beq ie1
         lda #<fakealloc
ie1      sta (sum),y
         php
         iny
         plp
         lda #>fakefree
         cpx #$0f
         beq ie2
         lda #>fakealloc
ie2      sta (sum),y
         dey
         dey
         lda #$4c
         sta (sum),y
         iny
         iny
         iny
         bne -
+        rts

fakealloc inc pages             ;pages at $6000 and $6100
         lda pages
         clc
         adc #$5f
         tay
         rts
fakefree dec pages
         rts

; print the text after the jsr
test     pla
         sta txt
         pla
         sta txt+1
         ldy #1
         ldx #0
-        lda (txt),y
         beq +
         jsr chrout
         inx
         iny
         bne -
+        stx column
         tya
         clc
         adc txt
         tax
         lda #0
         adc txt+1
         pha
         txa
         pha
         rts

; Z=1 or C=0: ok
checkc   lda #0
         rol a
check    php
-        lda #32
         jsr chrout
         inc column
         lda column
         cmp #28
         bcc -
         ldx #<t_yes
         ldy #>t_yes
         plp
         beq print
         inc failed
         ldx #<t_no
         ldy #>t_no
print    stx txt
         sty txt+1
         ldy #0
-        lda (txt),y
         beq +
         jsr chrout
         iny
         bne -
+        rts
t_yes    .null "ok", 13
t_no     .null "bad", 13

         .enc "ascii"
         .cdef " ~", 32
sock1    .word host, port1
sock2    .word host, port2
sock3    .word host, port3
sockbad  .word host, portbad
sockno   .word host, portno
host     .null "127.0.0.1"
port1    .null "7001"
port2    .null "7002"
port3    .null "7003"
portbad  .null "80"
portno   .null "7009"

failed   .byte 0
pages    .byte 0
column   .byte 0
rcode    .byte 0
replen   .byte 0
errors   .byte 0
rxpage   .byte 0
rxlow    .byte 0
txpage   .byte 0
txlow    .byte 0
txseed   .byte 0
rxseed   .byte 0
left     .word 0
secs     .word 0
tmpy     .byte 0
reply    .fill 48, 0

         .cerror * > driver
         *= driver
         .binary "build/driver.bin"
