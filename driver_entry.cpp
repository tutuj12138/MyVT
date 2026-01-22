#include <ntddk.h>
#include "log.h"
#include "vt.h"
#include "vcpu.h"
#include "vm_test.h"
#include <intrin.h>

#pragma warning(disable: 4100) // unreferenced formal parameter

EXTERN_C NTSTATUS DriverEntry(PDRIVER_OBJECT pDriver, PUNICODE_STRING pReg);



VOID DriverUnload(
	_In_ struct _DRIVER_OBJECT* DriverObject
)
{
	remove_all_ept_hooks();
	vm_stop(unlaunch_vm);
	log_info("MyVT Driver Unloaded\n");
}

NTSTATUS DriverEntry(PDRIVER_OBJECT pDriver, PUNICODE_STRING pReg)
{
	DbgBreakPoint();
	log_info("MyVT Driver Loaded\n");

	if (vm_start(launch_vm) == false)
	{
		log_error("start vmx failed\r\n");
		return STATUS_UNSUCCESSFUL;
	}
	pDriver->DriverUnload = DriverUnload;


	test_vm();

	/*int result[4] = { 0 };
	__cpuidex(reinterpret_cast<int*>(&result), 0x12138, 0);
	log_debug("rax : %x\r\n", result[0]);
	log_debug("rbx : %x\r\n", result[1]);
	log_debug("rcx : %x\r\n", result[2]);
	log_debug("rdx : %x\r\n", result[3]);*/

	/*// ÊÂ¼þ×¢Èë²âÊÔ
	int result[4] = { 0 };
	__cpuidex(reinterpret_cast<int*>(&result), 0x12131, 0);
	log_debug("rax : %x\r\n", result[0]);
	log_debug("rbx : %x\r\n", result[1]);
	log_debug("rcx : %x\r\n", result[2]);
	log_debug("rdx : %x\r\n", result[3]);*/


	auto lstar = __readmsr(IA32_LSTAR);
	log_debug("IA32_LSTAR msr value : %llx\r\n", lstar);

	

	test_ept_hook();

	DbgBreakPoint();
	return STATUS_SUCCESS;
}