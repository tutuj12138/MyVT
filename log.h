#pragma once


typedef enum _LOG_LEVEL {
	LOG_LEVEL_ERROR = 0,     // 错误
	LOG_LEVEL_WARNING,       // 警告  
	LOG_LEVEL_INFO,          // 信息
	LOG_LEVEL_DEBUG,         // 调试
	LOG_LEVEL_TRACE          // 跟踪
} LOG_LEVEL;

void log_message(LOG_LEVEL level, const char* format, ...);
#define log_error(format, ...)   log_message(LOG_LEVEL_ERROR, format, ##__VA_ARGS__)
#define log_warn(format, ...)     log_message(LOG_LEVEL_WARNING, format, ##__VA_ARGS__)  
#define log_info(format, ...)     log_message(LOG_LEVEL_INFO, format, ##__VA_ARGS__)
#define log_debug(format, ...)    log_message(LOG_LEVEL_DEBUG, format, ##__VA_ARGS__)
#define log_trace(format, ...)    log_message(LOG_LEVEL_TRACE, format, ##__VA_ARGS__)

void log_message_with_tag(LOG_LEVEL level, const char* tag, const char* format, ...);
#define log_error_tag(tag, format, ...)   log_message_with_tag(LOG_LEVEL_ERROR, tag, format, ##__VA_ARGS__)
#define log_warn_tag(tag, format, ...)    log_message_with_tag(LOG_LEVEL_WARNING, tag, format, ##__VA_ARGS__)
#define log_info_tag(tag, format, ...)    log_message_with_tag(LOG_LEVEL_INFO, tag, format, ##__VA_ARGS__)
#define log_debug_tag(tag, format, ...)   log_message_with_tag(LOG_LEVEL_DEBUG, tag, format, ##__VA_ARGS__)
#define log_trace_tag(tag, format, ...)   log_message_with_tag(LOG_LEVEL_TRACE, tag, format, ##__VA_ARGS__)


/*#define vmx_log_error_info \
{\
	uint64_t instruction_error = vmx_vmread(VMCS_VM_INSTRUCTION_ERROR);\
	log("vmx error code : %llX - ", instruction_error);\
	switch(instruction_error)\
	{\
		case 0: log("success\r\n"); break;\
		case 1: log("VMCALL executed in VMX root operation\r\n"); break;\
		case 2: log("VMCLEAR with invalid physical address\r\n"); break;\
		case 3: log("VMCLEAR with VMXON pointer\r\n"); break;\
		case 4: log("VMLAUNCH with non-clear VMCS\r\n"); break;\
		case 5: log("VMRESUME with non-launched VMCS\r\n"); break;\
		case 6: log("VMRESUME after VMXOFF (VMXOFF and VMXON between VMLAUNCH and VMRESUME)\r\n"); break;\
		case 7: log("VM entry with invalid control field(s)\r\n"); break;\
		case 8: log("VM entry with invalid host-state field(s)\r\n"); break;\
		case 9: log("VMPTRLD with invalid physical address\r\n"); break;\
		case 10: log("VMPTRLD with VMXON pointer\r\n"); break;\
		case 11:log("VMPTRLD with incorrect VMCS revision identifier\r\n"); break;\
		case 12:log("VMREAD/VMWRITE from/to unsupported VMCS component\r\n"); break;\
		case 13:log("VMWRITE to read-only VMCS component\r\n"); break;\
		case 15:log("VMXON executed in VMX root operation\r\n"); break;\
		case 16:log("VM entry with invalid executive-VMCS pointer\r\n"); break;\
		case 17:log("VM entry with non-launched executive VMCS\r\n"); break;\
		case 18:log(" VM entry with executive-VMCS pointer not VMXON pointer (when attempting to deactivate the dual-monitor treatment of SMIs and SMM)\r\n"); break;\
		case 19:log("VMCALL with non-clear VMCS (when attempting to activate the dual-monitor treatment of SMIs and SMM)\r\n"); break;\
		case 20:log("VMCALL with invalid VM-exit control fields\r\n"); break;\
		case 22:log("VMCALL with incorrect MSEG revision identifier (when attempting to activate the dual-monitor treatment of SMIs and SMM)\r\n"); break;\
		case 23:log("VMXOFF under dual-monitor treatment of SMIs and SMM\r\n"); break;\
		case 24:log("VMCALL with invalid SMM-monitor features (when attempting to activate the dual-monitor treatment of SMIs and SMM)\r\n"); break;\
		case 25:log(" VM entry with invalid VM-execution control fields in executive VMCS (when attempting to return from SMM)\r\n"); break;\
		case 26:log("VM entry with events blocked by MOV SS\r\n"); break;\
		case 28:log("Invalid operand to INVEPT/INVVPID\r\n"); break;\
		default: log("unknown error\r\n");break;\
	}\
}*/