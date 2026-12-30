# CADFIND: firmware calls (OM-5 Mark II 1.1). A firmware function's `call` carries the registers it saves and its frame: both
# are its own, read at its stock callers.
	.text
	.global	_find_task_start, _find_sleep, _find_frames, _find_frames_mask, _find_setting_read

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
