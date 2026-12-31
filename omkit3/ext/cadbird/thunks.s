# CADBIRD: trampolines and firmware calls (OM-5 Mark II 1.1). A firmware function's `call` carries the registers it saves
# and its frame: both are its own, read at its stock callers.
	.text
	.global	_bird_tramp_gate, _bird_tramp_body, _bird_tramp_new, _bird_tramp_target, _bird_scale, _bird_unflip, _bird_index

# In place of `call 0x606d8f97,[],0` at 0x6071ff46 (the answer in d0)
_bird_tramp_gate:
	add	-32,sp
	call	_bird_gate,[],0
	add	32,sp
	jmp	bird_gate_ret

# In place of 0x60720412..0x60720422 (C-AF running? then the empty body setter); bird_set_point asks the same question
_bird_tramp_body:
	add	-32,sp
	call	_bird_set_body,[],0
	add	32,sp
	jmp	bird_body_ret

# In place of the two `call 0x606da0d5,[a2],8` (a0: where the photographer's target goes), at 0x606d88d2 and 0x606d9e57
_bird_tramp_new:
	call	fw_target,[a2],8
	add	-32,sp
	call	_bird_new_target,[],0
	add	32,sp
	jmp	bird_new_ret

_bird_tramp_target:
	call	fw_target,[a2],8
	add	-32,sp
	call	_bird_read_target,[],0
	add	32,sp
	jmp	bird_target_ret

# d0 -> bird_scale_args
_bird_scale:
	movm	[d2,d3,a2,a3],(sp)
	add	-12,sp
	mov	d0,a2
	mov	(8,a2),d0
	mov	d0,(4,sp)
	mov	(12,a2),d0
	mov	d0,(8,sp)
	mov	(0,a2),d0
	mov	(4,a2),d1
	mov	a2,a0
	add	16,a0
	mov	a2,a1
	add	18,a1
	call	fw_scale,[d2,a2,a3],24
	add	12,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 value, d1 frame -> d0
_bird_unflip:
	movm	[d2,d3,a2,a3],(sp)
	add	-4,sp
	mov	1,a0
	call	fw_unflip,[d2,d3,a2],16
	add	4,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 x, d1 y -> d0
_bird_index:
	movm	[d2,d3,a2,a3],(sp)
	add	-4,sp
	call	fw_index,[d2],20
	add	4,sp
	movm	(sp),[d2,d3,a2,a3]
	rets
