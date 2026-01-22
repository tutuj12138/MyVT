.code

asm_read_es proc
	xor eax,eax;
	mov ax,es;
	ret;
asm_read_es endp

asm_read_cs proc
	xor eax,eax;
	mov ax,cs;
	ret;
asm_read_cs endp

asm_read_ss proc
	xor eax,eax;
	mov ax,ss;
	ret;
asm_read_ss endp

asm_read_ds proc
	xor eax,eax;
	mov ax,ds;
	ret;
asm_read_ds endp

asm_read_fs proc
	xor eax,eax;
	mov ax,fs;
	ret;
asm_read_fs endp

asm_read_gs proc
	xor eax,eax;
	mov ax,gs;
	ret;
asm_read_gs endp

asm_read_tr proc
	xor eax,eax;
	str ax;
	ret;
asm_read_tr endp

asm_read_ldtr proc
	xor eax,eax;
	sldt ax
	ret;
asm_read_ldtr endp

asm_invd proc
	invd
	ret
asm_invd endp;

asm_write_ds proc
  mov ds, cx
  ret
asm_write_ds endp

asm_write_es proc
  mov es, cx
  ret
asm_write_es endp

asm_write_fs proc
  mov fs, cx
  ret
asm_write_fs endp

asm_write_gs proc
  mov gs, cx
  ret
asm_write_gs endp

asm_write_tr proc
  ltr cx
  ret
asm_write_tr endp

asm_write_ldtr proc
  lldt cx
  ret
asm_write_ldtr endp

end