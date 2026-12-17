# CADDRV: trampolines and firmware calls (OM-5 Mark II 1.1), as the Caduceus 0.2.0 queue had them in core's thunks.s.
# Calls and jumps to firmware addresses are 32-bit PC-relative fields: the extension's second relocation list
# (tools/mkmod.py --ext), corrected by the loader.
	.text
	.global	_cad_setting_read, _cad_setting_write, _cad_setting_get, _cad_ui_call_write, _cad_ui_call_selectable
	.global	_cad_call_a0, _cad_ui_timer, _cad_tramp_pmkey, _cad_orig_pmkey, _cad_tramp_scp_pm, _cad_tramp_pm_built

# d0 id -> d0 value (the firmware's raw settings read)
_cad_setting_read:
	add	-4,sp
	call	f_setting_read,[],4
	add	4,sp
	rets

# d0 id, d1 value: the firmware's setter, as the camera's own editors call it
_cad_setting_write:
	mov	1,a0
	add	-4,sp
	call	cad_f_setter,[d2,d3,a2,a3],20
	add	4,sp
	rets

# d0 id -> d0 value: the firmware's getter 0x602d000d (reads the WB shifts too)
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

	.data
	.balign	4
_cad_touch_orig:
	.long	0
