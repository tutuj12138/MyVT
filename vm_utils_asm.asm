.code

vmx_invept proc
  invept rcx, oword ptr [rdx]
  ret
vmx_invept endp

end