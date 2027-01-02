# CADDRV: trampolines and firmware calls (OM-5 Mark II 1.1), as the Caduceus 0.2.0 queue had them in core's thunks.s.
# Calls and jumps to firmware addresses are 32-bit PC-relative fields: the extension's second relocation list
# (tools/mkmod.py --ext), corrected by the loader.
	.text
	.global	_cad_mbx_make, _cad_mbx_send, _cad_mbx_get, _cad_play_take, _cad_play_give, _cad_play_stop, _cad_play_yc
	.global	_cad_play_size, _cad_play_full, _cad_buf_address, _cad_dcf_index, _cad_dcf_node, _cad_dcf_check
	.global	_cad_key_up, _cad_gui_post, _cad_tramp_raw_touch, _cad_tramp_raw_play, _cad_tramp_raw_play_up
	.global	_cad_tramp_raw_key, _cad_tramp_raw_press, _cad_tramp_raw_rec, _cad_tramp_raw_end, _cad_tramp_raw_start, _cad_tramp_raw_told, _cad_tramp_raw_shot, _cad_call_regs, _cad_raw_edit, _cad_raw_common, _cad_raw_free, _cad_alloc_mode, _cad_alloc_own, _cad_raw_head_get, _cad_raw_head_put, _cad_sleep
	.global	_cad_stack_rule, _cad_setting_read, _cad_setting_get, _cad_ui_call_write, _cad_ui_call_read, _cad_ui_call_selectable
	.global	_cad_call_a0, _cad_ui_timer, _cad_tramp_pmkey, _cad_orig_pmkey, _cad_tramp_scp_pm, _cad_tramp_pm_built

# d0 id -> d0 value (the firmware's raw settings read)
_cad_setting_read:
	add	-4,sp
	call	f_setting_read,[],4
	add	4,sp
	rets

# -> d0 1: the camera's focus stacking rule allows the mounted lens (0x606d550e; stack.c)
_cad_stack_rule:
	add	-4,sp
	call	f_stack_rule,[d2],8
	extbu	d0
	add	4,sp
	rets

# d0 id -> d0 value: the firmware's getter 0x602d000d (prof.c's picture mode read of 111 on CPU 0)
_cad_setting_get:
	add	-4,sp
	call	f_setting_get,[],4
	add	4,sp
	rets

# d0 id, d1 value: the UI settings object's method +0, kind 0 (core's write wrapper in front of it)
_cad_ui_call_write:
	movm	[d2,d3,a2,a3],(sp)
	add	-24,sp
	mov	d1,a1
	clr	d1
	mov	(ui_obj_ptr),a0
	mov	(a0),a2
	mov	(a2),a2
	calls	(a2)
	ret	[d2,d3,a2,a3],40

# d0 id -> d0 value: the object's method +8 (core's read wrapper in front of it)
_cad_ui_call_read:
	movm	[d2,d3,a2,a3],(sp)
	add	-24,sp
	mov	sp,a1
	add	20,a1
	clr	d1
	mov	d1,(20,sp)
	mov	(ui_obj_ptr),a0
	mov	(a0),a2
	mov	(8,a2),a2
	calls	(a2)
	mov	(20,sp),d0
	ret	[d2,d3,a2,a3],40

# d0 id, d1 value -> d0: the object's method +36 (1 - it may be chosen now)
_cad_ui_call_selectable:
	movm	[d2,d3,a2,a3],(sp)
	add	-24,sp
	mov	(ui_obj_ptr),a0
	mov	(a0),a2
	mov	(36,a2),a2
	calls	(a2)
	ret	[d2,d3,a2,a3],40

# d0 a function, d1 its object (a0)
_cad_call_a0:
	movm	[d2,d3,a2,a3],(sp)
	mov	d0,a1
	mov	d1,a0
	add	-8,sp
	calls	(a1)
	add	8,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# d0 ms, d1 the screen's container: its timer (event 500) restarted
_cad_ui_timer:
	mov	d1,a0
	mov	d0,d1
	mov	500,d0
	add	-4,sp
	call	ut_timer_fw,[d2,d3],12
	add	4,sp
	rets

# The picture mode screen's action 0x60ed5c18 (state 0x418): its registers as cad_regs to cad_hook_pmkey
_cad_tramp_pmkey:
	add	-24,sp
	mov	d0,(0,sp)
	mov	d1,(4,sp)
	mov	a0,(8,sp)
	mov	a1,(12,sp)
	mov	(28,sp),d0			# the caller's stack word, kept for the original (the action takes none: harmless)
	mov	d0,(16,sp)
	mov	sp,a0
	mov	a0,d0
	mov	(8,a0),a0
	movm	[d2,d3,a2,a3,other],(sp)
	mov	psw,d1
	add	-4,sp
	mov	d1,(sp)
	add	-32,sp
	call	_cad_hook_pmkey,[],0
	add	32,sp
	mov	(sp),d1
	add	4,sp
	mov	d1,psw
	movm	(sp),[d2,d3,a2,a3,other]
	mov	(20,sp),d0			# result
	add	24,sp
	rets

# The original action by cad_regs (d0 from C)
_cad_orig_pmkey:
	movm	[d2,d3,a2,a3],(sp)
	mov	d0,a2
	add	-8,sp
	mov	(16,a2),d0
	mov	d0,(4,sp)
	mov	(0,a2),d0
	mov	(4,a2),d1
	mov	(8,a2),a0
	mov	(12,a2),a1
	calls	orig_pmkey_body
	add	8,sp
	movm	(sp),[d2,d3,a2,a3]
	rets
orig_pmkey_body:
	.byte	0xcf,0xf0,0xf8,0xfe,0xc8	# displaced: movm [d2,d3,a2,a3],(sp); add -56,sp
	jmp	pmkey_back

# The control panel's Picture Mode cell, in place of its call 0x60f14fee (d0 the origin): armed, then the call
_cad_tramp_scp_pm:
	add	-32,sp
	call	_cad_pm_entry_arm,[],0
	add	32,sp
	call	pm_origin_set,[],0
	jmp	scp_pm_back

# The screen's constructor, in place of its last call (0x608f0a26, then method 1064 with 1): the same, then the entry
_cad_tramp_pm_built:
	call	pm_show_get,[],4
	mov	(a0),a1
	mov	1,d0
	mov	(1064,a1),a1
	calls	(a1)
	add	-32,sp
	call	_cad_pm_built,[],0
	add	32,sp
	ret	[d2,a2,a3],32

# The stock callback of setting 111: the picture mode rebuilt (after a stock mode's own setting is written)
	.global	_cad_fw_mode_changed
_cad_fw_mode_changed:
	add	-4,sp
	mov	f_mode_changed,a0
	calls	(a0)
	add	4,sp
	rets

# Touch (0.2.0 core 0046-0048, draw.c): the gesture engine's callback word 0x620c8984 (0x601ac7b2: a0 the record, calls
# (a1); tp_gesture_post 0x601accb3 the same), switched to this through the broker (CADDRV's region). cad_touch_seen(record)
# copies it (uncached ring), then the callback kept in cad_touch_orig (read through the uncached alias) with d0, d1, a0
# as they came; its d0 back. Not called when cad_touch_seen answers 1 (held back over a whole-screen drawing): d0 0
	.global	_cad_tramp_touch, _cad_touch_orig
_cad_tramp_touch:
	movm	[d2,d3,a2,a3],(sp)
	add	-12,sp
	mov	d0,d2
	mov	d1,d3
	mov	a0,a2
	mov	a0,d0
	add	-32,sp
	call	_cad_touch_seen,[],0
	add	32,sp
	cmp	0,d0
	bne	1f
	mov	d2,d0
	mov	d3,d1
	mov	a2,a0
	mov	(_cad_touch_orig+0x40000000),a3
	calls	(a3)
	ret	[d2,d3,a2,a3],28
1:	clr	d0
	ret	[d2,d3,a2,a3],28

# The RAW edit (raw.c). Methods and an action of the GUI's reached through their class's table (word hooks): the Yes / No preview screen's dials and keys,
# its record button, the edit's start and its end. The registers as cad_regs to C, its result back in d0
_cad_tramp_raw_key:
	mov	_cad_hook_raw_key,a1
	bra	raw_method
_cad_tramp_raw_press:
	mov	_cad_hook_raw_press,a1
	bra	raw_method
_cad_tramp_raw_rec:
	mov	_cad_hook_raw_rec,a1
	bra	raw_method
_cad_tramp_raw_touch:
	mov	_cad_hook_raw_touch,a1
	bra	raw_method
_cad_tramp_raw_play:
	mov	_cad_hook_raw_play,a1
	bra	raw_method
_cad_tramp_raw_play_up:
	mov	_cad_hook_raw_play_up,a1
	bra	raw_method
_cad_tramp_raw_end:
	mov	_cad_hook_raw_end,a1
	bra	raw_method
# the edit's observer, called by the GUI task: d0, d1, a1 as the camera's own (raw.c TOLD_STOCK)
_cad_tramp_raw_told:
	add	-24,sp
	mov	a1,(12,sp)
	mov	_cad_hook_raw_told,a1
	bra	raw_regs
_cad_tramp_raw_start:
	add	-24,sp				# its a1 is an argument: kept
	mov	a1,(12,sp)
	mov	_cad_hook_raw_start,a1
	bra	raw_regs
raw_method:
	add	-24,sp
raw_regs:
	mov	d0,(0,sp)
	mov	d1,(4,sp)
	mov	a0,(8,sp)
	mov	sp,a0
	mov	a0,d0
	add	-32,sp
	calls	(a1)
	add	32,sp
	mov	(20,sp),d0			# result
	add	24,sp
	rets

# d0 a key's code -> d0 0 held (core's drv_key_up)
_cad_key_up:
	add	-4,sp
	call	f_key_up,[d2,d3,a2,a3],24
	add	4,sp
	rets

# d0 a function, d1 cad_regs: called with their d0, d1, a0, a1; its d0
_cad_call_regs:
	movm	[d2,d3,a2,a3],(sp)
	mov	d0,a2
	mov	d1,a3
	add	-16,sp
	mov	(0,a3),d0
	mov	(4,a3),d1
	mov	(8,a3),a0
	mov	(12,a3),a1
	calls	(a2)
	add	16,sp
	movm	(sp),[d2,d3,a2,a3]
	rets

# -> d0: the RAW edit's object; the GUI's common object. Reached by `call` alone (no prologue of their own)
_cad_raw_edit:
	add	-8,sp
	call	raw_edit_get,[],4
	mov	a0,d0
	add	8,sp
	rets
_cad_raw_common:
	add	-8,sp
	call	raw_gui_get,[],4
	mov	a0,d0
	add	8,sp
	rets

# The image allocator's layout: d0 1 the large one (what the camera's own Image Overlay and RAW to YC call before their job),
# ... and by the camera's settings again (what they call after it)
_cad_alloc_mode:
	add	-4,sp
	call	alloc_mode_set,[d2],24
	add	4,sp
	rets
_cad_alloc_own:
	add	-4,sp
	call	alloc_mode_own,[],4
	add	4,sp
	rets

# d0 the id of a piece of the GUI's shared data, d1 where to, (12,sp) its size: copied; 1 done, 0 not
_cad_raw_head_get:
	mov	d1,a0
	mov	(12,sp),d1
	add	-8,sp
	call	raw_data_get,[],4
	add	8,sp
	exthu	d0
	rets

# d0 the id, d1 its size, (12,sp) from where: set, and the parts of the screens that show it told; 1 done, 0 not
_cad_raw_head_put:
	mov	(12,sp),a0
	mov	1,a1
	add	-4,sp
	call	raw_data_put,[d2,a2],16
	add	4,sp
	exthu	d0
	rets

# -> d0: 1 - the component behind the RAW edit takes a request now, 0 it is still at the one before
_cad_raw_free:
	add	-8,sp
	call	raw_comp_get,[],4		# a0
	call	raw_comp_free,[],4
	add	8,sp
	rets

# d0 a GUI event, d1 its data: into the GUI's queue
_cad_gui_post:
	add	-4,sp
	call	gui_post,[a2],64
	add	4,sp
	rets

# d0 ms: the firmware's task sleep (the RAW edit's task)
_cad_sleep:
	add	-4,sp
	call	f_sleep,[d2],8
	add	4,sp
	rets

# A photo's RAW developed while shooting (rawphoto.c): the firmware's mailboxes, its playback memory and the card's list, each by
# the plain call its own callers make
_cad_mbx_make:					# d0 name -> d0 id
	mov	d0,a0
	clr	d0
	mov	d0,a1
	mov	16,d0
	mov	1,d1
	add	-4,sp
	call	f_mbx_make,[d2,d3,a2,a3],48
	add	4,sp
	rets
_cad_mbx_send:					# d0 id, d1 {address, bytes}
	mov	d1,a0
	clr	d1
	add	-4,sp
	call	f_mbx_send,[d2,d3,a2,a3],48
	add	4,sp
	rets
_cad_mbx_get:
	mov	d1,a0
	clr	d1
	add	-4,sp
	call	f_mbx_get,[d2,d3,a2,a3],44
	add	4,sp
	rets
_cad_play_take:
	add	-4,sp
	call	f_play_take,[d2,d3,a2,a3],80
	add	4,sp
	rets
_cad_play_give:
	add	-4,sp
	call	f_play_give,[d2,d3,a2,a3],60
	add	4,sp
	rets
_cad_play_stop:
	add	-4,sp
	call	f_play_stop,[],0
	add	4,sp
	rets
_cad_play_yc:
	add	-4,sp
	call	f_play_yc,[d2,d3],24
	add	4,sp
	exthu	d0
	rets
_cad_play_size:
	add	-4,sp
	call	f_play_size,[d2,a2],24
	add	4,sp
	mov	a0,d0
	rets
_cad_play_full:
	add	-4,sp
	call	f_play_full,[d2,d3],24
	add	4,sp
	rets
_cad_buf_address:
	add	-4,sp
	call	f_buf_address,[d2,d3,a2,a3],44
	add	4,sp
	rets
_cad_dcf_index:					# d0 the path
	mov	d0,a0
	add	-4,sp
	call	f_dcf_index,[d2,a2,a3],16
	add	4,sp
	rets
_cad_dcf_node:					# d0 the place on drive 0
	mov	d0,d1
	clr	d0
	add	-4,sp
	call	f_dcf_node,[d2,d3,a2,a3],36
	add	4,sp
	mov	a0,d0
	rets
_cad_dcf_check:					# d0 the record
	mov	d0,a0
	add	-4,sp
	call	f_dcf_check,[],0
	add	4,sp
	exthu	d0
	rets

# The RAW edit's shooting parameters just filled (0x614ce874, in 0x614ce7d9): S to cad_raw_shot(S, kind), every register
# kept; then the displaced call and the one after it
_cad_tramp_raw_shot:
	movm	[d2,d3,a2,a3,other],(sp)
	mov	psw,d0
	add	-4,sp
	mov	d0,(sp)
	mov	a2,d0				# S
	movhu	(16,a3),d1			# 0 Current, 1 and 2 Custom, 4 ART bracketing, 7 pixel shift
	add	-32,sp
	call	_cad_raw_shot,[],0
	add	32,sp
	mov	(sp),d0
	add	4,sp
	mov	d0,psw
	movm	(sp),[d2,d3,a2,a3,other]
	movbu	(28735,a2),d0			# the mode, as the look has it
	call	raw_shot_art,[],0
	jmp	raw_shot_back

	.data
	.balign	4
_cad_touch_orig:
	.long	0
