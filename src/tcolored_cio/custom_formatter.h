#pragma once

#include <tstr.h>

// custom formatter stuff

typedef tstr (*CustomFormatterFunction)(const void* arg);

#define CUSTOM_FORMATTER_NAME_FOR(name) \
	colored_cio_internal_name_for_custom_formatter_type__##name##__impl

#define DEFINE_COLOR_CUSTOM_FORMATTER(TypeName) \
	tstr CUSTOM_FORMATTER_NAME_FOR(TypeName)(const TypeName* arg)

#define USE_CUSTOM_FORMATTER(TypeName, argument) \
	((void*)CUSTOM_FORMATTER_NAME_FOR(TypeName)), ((void*)&(argument))

#define IMPLEMENT_COLOR_CUSTOM_FORMATTER(TypeName, type_name) \
	tstr CUSTOM_FORMATTER_NAME_FOR(TypeName)(const TypeName* type_name)
