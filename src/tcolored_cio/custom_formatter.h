#pragma once

#include <tstr.h>

// custom formatter stuff

typedef tstr (*CustomFormatterFunction)(const void* arg);

#define CUSTOM_FORMATTER_NAME_FOR(name) \
	colored_cio_internal_name_for_custom_formatter_type__##name##__impl

#define DEFINE_COLOR_CUSTOM_FORMATTER(TypeName) \
	tstr CUSTOM_FORMATTER_NAME_FOR(TypeName)(const TypeName* arg)

#if defined(__GNUC__) && (!(defined(__clang__)))
	#define COLORED_CIO_IMPL_CONVERT_FN_PTR_TO_VOID_PTR(TypeName, arg) \
		(((union { \
			 tstr (*fn)(const TypeName* arg); \
			 void* data; \
		 }){ .fn = (arg) }) \
		     .data)

#else
	#define COLORED_CIO_IMPL_CONVERT_FN_PTR_TO_VOID_PTR(TypeName, arg) ((void*)(arg))
#endif

#define USE_CUSTOM_FORMATTER(TypeName, argument) \
	COLORED_CIO_IMPL_CONVERT_FN_PTR_TO_VOID_PTR(TypeName, CUSTOM_FORMATTER_NAME_FOR(TypeName)), \
	    ((void*)&(argument))

#define IMPLEMENT_COLOR_CUSTOM_FORMATTER(TypeName, type_name) \
	tstr CUSTOM_FORMATTER_NAME_FOR(TypeName)(const TypeName* type_name)
