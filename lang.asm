PUSH 3
POP BX ; start of stack frame

; now we start call func0

CALL func0
HLT
; 
 ; this is func named main, k_params: 0, sz(stack): 1
:func0
; var pivo, id = 1
PUSH 10
; ... = ... (asign)
PUSH BX
PUSH 1
ADD
POP CX
POP [CX]
; now we start call func2

PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; pivo

PUSH BX
PUSH 2
ADD
POP CX
POP [CX]
PUSH BX
PUSH 1
ADD
POP BX
CALL func2
PUSH BX
PUSH -1
ADD
POP BX
PUSH AX
OUT
RET
; 
 ; this is func named fib, k_params: 1, sz(stack): 1
:func2
PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; pivo

PUSH 1
JE 1eq0x55a54b61b2e0
PUSH 0
JMP 2eq0x55a54b61b2e0
:1eq0x55a54b61b2e0
PUSH 1
:2eq0x55a54b61b2e0
PUSH 0
JE if0x55a54b61b280
PUSH 1
POP AX
RET
:if0x55a54b61b280
PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; pivo

PUSH 2
JE 1eq0x55a54b61b460
PUSH 0
JMP 2eq0x55a54b61b460
:1eq0x55a54b61b460
PUSH 1
:2eq0x55a54b61b460
PUSH 0
JE if0x55a54b61b400
PUSH 1
POP AX
RET
:if0x55a54b61b400
; now we start call func2

PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; pivo

PUSH 1
SUB
PUSH BX
PUSH 2
ADD
POP CX
POP [CX]
PUSH BX
PUSH 1
ADD
POP BX
CALL func2
PUSH BX
PUSH -1
ADD
POP BX
PUSH AX
; now we start call func2

PUSH BX
PUSH 1
ADD
POP CX
PUSH [CX]
; pivo

PUSH 2
SUB
PUSH BX
PUSH 2
ADD
POP CX
POP [CX]
PUSH BX
PUSH 1
ADD
POP BX
CALL func2
PUSH BX
PUSH -1
ADD
POP BX
PUSH AX
ADD
POP AX
RET
