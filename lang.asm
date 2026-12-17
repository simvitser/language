PUSH 4
POP BX ; start of stack frame

; now we start call func0

CALL func0
HLT
; 
 ; this is func named main, k_params: 0, sz(stack): 0
:func0
; now we start call func1

PUSH 5
PUSH BX
PUSH 1
ADD
POP CX
POP [CX]
CALL func1
PUSH AX
PUSH 7
ADD
OUT
PUSH 0
POP AX
RET
; 
 ; this is func named SixtySix, k_params: 1, sz(stack): 2
:func1
; var c, id = 2
PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; a

PUSH 1
SUB
PUSH 0
JE if0x7bbdf31e0a00
PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; a

; now we start call func1

PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; a

PUSH 1
SUB
PUSH BX
PUSH 3
ADD
POP CX
POP [CX]
PUSH BX
PUSH 2
ADD
POP BX
CALL func1
PUSH BX
PUSH -2
ADD
POP BX
PUSH AX
MUL
PUSH BX
PUSH 1
ADD
POP CX
POP [CX]
:if0x7bbdf31e0a00
PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; a

POP AX
RET
