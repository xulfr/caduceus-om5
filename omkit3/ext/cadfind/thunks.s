# CADFIND: firmware calls (OM-5 Mark II 1.1). A firmware function's `call` carries the registers it saves and its frame: both
# are its own, read at its stock callers.
	.text
	.global	_find_task_start, _find_sleep, _find_frames, _find_frames_mask, _find_setting_read, _find_draw_frame, _find_tramp_draw
	.global	_find_surface, _find_tramp_check, _find_tramp_face, _find_tramp_points, _find_tramp_away
	.global	_find_tramp_erase, _find_tramp_key, _find_tramp_sign

# d0 name, d1 entry, then (12,sp) priority, (16,sp) stack bytes -> d0: the task, or under 1. Started at once, its stack from
# the kernel's own pool
_find_task_start:
	mov	(12,sp),a0
	mov	(16,sp),a1
	movm	[d2,d3,a2,a3],(sp)
	add	-16,sp
	mov	a0,(4,sp)
	mov	a1,(8,sp)
	mov	0,a0
	mov	a0,(12,sp)
	mov	d0,a0
	mov	d1,a1
	mov	2,d0
	clr	d1
	call	fw_task_start,[d2,d3,a2,a3],56
	add	16,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 ms
_find_sleep:
	movm	[d2,d3,a2,a3],(sp)
	add	-4,sp
	call	f_sleep,[d2],8
	add	4,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 count, d1 the frames (copied)
_find_frames:
	movm	[d2,d3,a2,a3],(sp)
	add	-4,sp
	mov	d1,a0
	mov	d0,d1
	mov	4,d0
	call	fw_frames,[d2,d3,a2,a3],20
	add	4,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 the mask
_find_frames_mask:
	movm	[d2,d3,a2,a3],(sp)
	add	-4,sp
	call	fw_frames_mask,[d2],8
	add	4,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 id -> d0 value (the firmware's raw settings read)
_find_setting_read:
	add	-4,sp
	call	f_setting_read,[],4
	add	4,sp
	rets

# d0 the surface, d1 one frame ready to draw
_find_draw_frame:
	movm	[d2,d3,a2,a3],(sp)
	add	-4,sp
	mov	d1,a0
	mov	1,d1
	mov	d1,a1
	call	fw_draw_frames,[d2,d3,a2,a3],24
	add	4,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 the surface -> d0 where its first pixel is, 0 none
_find_surface:
	movm	[d2,d3,a2,a3],(sp)
	add	-4,sp
	call	fw_surface,[d2,d3,a2,a3],44
	add	4,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# In the place of two of the camera's functions, each called through a pointer: ours answers, or the camera's own does with what
# it was given
_find_tramp_check:
	add	-28,sp
	mov	d0,(12,sp)
	mov	d1,(16,sp)
	mov	a0,(20,sp)
	mov	a1,(24,sp)
	call	_controls_check,[],0
	cmp	0,d0
	bge	1f
	mov	(12,sp),d0
	mov	(16,sp),d1
	mov	(20,sp),a0
	mov	(24,sp),a1
	add	28,sp
	jmp	fw_face_check
1:
	add	28,sp
	rets

# selectFace(d0): 0 it went well
_find_tramp_face:
	add	-28,sp
	mov	d0,(12,sp)
	mov	d1,(16,sp)
	mov	a0,(20,sp)
	mov	a1,(24,sp)
	call	_controls_face,[],0
	cmp	0,d0
	bne	2f
	mov	(12,sp),d0
	mov	(16,sp),d1
	mov	(20,sp),a0
	mov	(24,sp),a1
	add	28,sp
	jmp	fw_face_select
2:
	add	28,sp
	clr	d0
	rets

# In place of `call 0x60cca672,[d2,d3,a2,a3],24` at 0x60cc24b0 (d0 the surface, d1 the number, a0 the frames, a1 1)
_find_tramp_draw:
	add	-32,sp
	mov	a0,(12,sp)
	call	_find_draw_list,[],0
	add	32,sp
	jmp	find_draw_ret

# In place of `call 0x60046a1f,[d2,d3,a2,a3],20` at 0x606ddbda and 0x606dd655 (d0 4, d1 the number, a0 the camera's AF points)
_find_tramp_points:
	add	-32,sp
	mov	d1,d0
	mov	a0,d1
	call	_find_points,[],0
	add	32,sp
	jmp	find_points_ret

_find_tramp_away:
	add	-32,sp
	mov	d1,d0
	mov	a0,d1
	call	_find_points,[],0
	add	32,sp
	jmp	find_away_ret

# In place of `call 0x60cca672,[d2,d3,a2,a3],24` at 0x60cc1e28, which takes the frames drawn last on a surface away by drawing them
# again in colour 0 (d0 the surface, d1 the number, a0 the frames, a1 0): what we drew beside them first, then the camera's call
_find_tramp_erase:
	add	-28,sp
	mov	d0,(12,sp)
	mov	d1,(16,sp)
	mov	a0,(20,sp)
	mov	a1,(24,sp)
	call	_find_erase,[],0
	mov	(12,sp),d0
	mov	(16,sp),d1
	mov	(20,sp),a0
	mov	(24,sp),a1
	add	28,sp
	call	fw_draw_frames,[d2,d3,a2,a3],24
	jmp	find_erase_ret

# In place of `call 0x60cfdf32,[d2,d3],12` at 0x60d3c1d5 (d0 the key's event, once for each press and each release): an event that is
# ours goes no further, to the same return as the camera's own that it drops
_find_tramp_key:
	add	-28,sp
	mov	d0,(12,sp)
	call	_controls_key,[],0
	cmp	0,d0
	bne	3f
	mov	(12,sp),d0
	add	28,sp
	call	fw_key_kind,[d2,d3],12
	jmp	find_key_ret
3:
	add	28,sp
	jmp	find_key_drop

# In place of `mov a2,(4,sp); mov a3,a0; mov (8,sp),d0` at 0x60ebac74, just after the shooting screen read setting 241 to (8,sp) for
# its Face & Eye sign (the read's own call crosses a cache line): a2 is where the sign's state goes
_find_tramp_sign:
	mov	sp,a0
	add	8,a0
	mov	a0,d0
	mov	a2,d1
	add	-28,sp
	call	_controls_sign,[],0
	add	28,sp
	mov	a2,(4,sp)
	mov	a3,a0
	mov	(8,sp),d0
	jmp	find_sign_ret
