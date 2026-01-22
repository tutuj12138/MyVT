#include "vm_test.h"
#include "vmcall.h"
#include "log.h"


uint64_t test_vm()
{
	vmcall_args args;
	args.code.code = vmcall_test;
	args.code.key = key;
	return vmx_vmcall(args);
}

static uint64_t a = 0;

NTSTATUS
NTAPI
MyNtOpenProcess(
	_Out_ PHANDLE ProcessHandle,
	_In_ ACCESS_MASK DesiredAccess,
	_In_ POBJECT_ATTRIBUTES ObjectAttributes,
	_In_opt_ PCLIENT_ID ClientId
)
{
	UNREFERENCED_PARAMETER(ProcessHandle);
	UNREFERENCED_PARAMETER(DesiredAccess);
	UNREFERENCED_PARAMETER(ObjectAttributes);
	UNREFERENCED_PARAMETER(ClientId);

	log_debug("MyNtOpenProcess called!\r\n");

	return reinterpret_cast<NTSTATUS
	(*)(
		_Out_ PHANDLE ProcessHandle,
		_In_ ACCESS_MASK DesiredAccess,
		_In_ POBJECT_ATTRIBUTES ObjectAttributes,
		_In_opt_ PCLIENT_ID ClientId)>(a)(ProcessHandle, DesiredAccess, ObjectAttributes, ClientId);
	 
}

void test_ept_hook()
{
	a = install_ept_hook(reinterpret_cast<uint64_t>(NtOpenProcess), reinterpret_cast<uint64_t>(MyNtOpenProcess));
	log_debug("a = %p\r\n", a);
}

