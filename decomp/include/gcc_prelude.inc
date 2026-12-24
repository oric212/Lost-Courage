# Put in front of the compiler's output so that the modern assembler encodes it as Sony's did.
# Add a rule only when a function proves that it is needed, and name that function here.

# Sony's assembler wrote `move` as `daddu rd, rs, $zero`.
.macro move rd, rs
    daddu \rd, \rs, $0
.endm
