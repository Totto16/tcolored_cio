#include "./fprintf.h"

#include <errno.h>
#include <stdarg.h>
#include <unistd.h>

#include <tstr.h>

#include "./custom_formatter.h"

static int64_t fprintf_tstr_partial(FILE* stream, tstr_view str, va_list ap) {

	// TODO(Totto): fprintf needs a null terminated string, so we construct one here, but we should
	// make
	// this API alloc-less if possible, but that requires rewriting fprintf
	tstr str_alloc = tstr_from_view(str);

	if(tstr_is_null(&str_alloc)) {
		errno = ENOMEM;
		return -1;
	}
#if defined(__GNUC__) || defined(__clang__)
	#pragma GCC diagnostic push
	#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif
	int result = vfprintf(stream, tstr_cstr(&str_alloc), ap);

#if defined(__GNUC__) || defined(__clang__)
	#pragma GCC diagnostic pop
#endif

	tstr_free(&str_alloc);

	return result;
}

static int64_t fprintf_single_color(FILE* stream, tstr_view str) {

	int result = fprintf(stream, "\x1B[" TSTR_FMT "m", TSV_FMT_ARGS(str));

	return result;
}

int64_t COLORED_CIO_FPRINTF_PRINTF_ATTR(2, 3)
    tcolored_cio_fprintf(FILE* stream, const char* const fmt, ...) {

	va_list args;

	bool tty = isatty(fileno(stream)) == 1;

	va_start(args, fmt);

	int64_t total_written = 0;
	size_t offs = 0;
	size_t i = 0;

	for(; fmt[i] != '\0'; ++i) {
		unsigned char character = fmt[i];

		if(character == COLORED_CIO_FPRINTF_COLOR_START_MARKER_CHAR) {
			// have a start, flush the previous string
			if(offs != i) {
				// we need to do something
				tstr_view view = { .data = fmt + offs, .len = i - offs };
				int64_t result = fprintf_tstr_partial(stream, view, args);
				if(result < 0) {
					return result;
				}
				total_written += result;
			}
			const size_t start_idx = i;

			// now search for the end character

			size_t end_idx = start_idx;

			for(++i; fmt[i] != '\0'; ++i) {
				unsigned char character_2 = fmt[i];
				if(character_2 == COLORED_CIO_FPRINTF_COLOR_START_MARKER_CHAR) {
					// error, expected end first
					errno = EINVAL;
					return -1;
				} else if(character_2 == COLORED_CIO_FPRINTF_COLOR_END_MARKER_CHAR) {
					end_idx = i;
					break;
				}
			}

			if(end_idx == start_idx) {
				// we didn't find the end
				errno = EINVAL;
				return -1;
			}

			tstr_view color_info = { .data = fmt + start_idx + 1, .len = end_idx - start_idx - 1 };

			if(color_info.len > 0 &&
			   color_info.data[0] == COLORED_CIO_FPRINTF_COLOR_SPECIAL_MARKER_CHAR) {
				// we have a special char
				// this needs to be treated as we maybe need to use one arg (if we got COLOR_FMT)

				tstr_view special_meaning = tstr_sub_until_end(color_info, 1);

				if(tstr_view_eq_view(special_meaning,
				                     TSTR_VIEW_LIT(COLORED_CIO_FPRINTF_COLOR_SPECIAL_TYPE_NONE))) {
					// no-op, this is for format strings, so here we just ignore it
				} else if(tstr_view_eq_view(
				              special_meaning,
				              TSTR_VIEW_LIT(COLORED_CIO_FPRINTF_COLOR_SPECIAL_TYPE_COLOR_FMT))) {
					// we have a format char command, get the next argument as ColorType and print
					// it, the special identifier for this has %p in it so that printf doesn't
					// complain, as we pass a %p and a void* as color formatter (it's a char*, and
					// we don't want to use %s)

					// we always get the color, only format when in a tty
					ColorType color = va_arg(args, ColorType);

					// do the same parsing as before xD

					tstr_view color_raw = tstr_view_from((char*)color);

					if(color_raw.len < 3) {
						// this can't be a color
						errno = EINVAL;
						return -1;
					}

					if((const unsigned char)color_raw.data[0] !=
					   COLORED_CIO_FPRINTF_COLOR_START_MARKER_CHAR) {
						// invalid color
						errno = EINVAL;
						return -1;
					} else if((const unsigned char)color_raw.data[color_raw.len - 1] !=
					          COLORED_CIO_FPRINTF_COLOR_END_MARKER_CHAR) {
						// invalid color
						errno = EINVAL;
						return -1;
					}

					tstr_view color_info2 = tstr_sub(color_raw, 1, color_raw.len - 2);

					if(color_info2.len > 0 &&
					   color_info2.data[0] == COLORED_CIO_FPRINTF_COLOR_SPECIAL_MARKER_CHAR) {
						// we have a special char (nested)

						tstr_view special_meaning = tstr_sub_until_end(color_info2, 1);

						if(tstr_view_eq_view(
						       special_meaning,
						       TSTR_VIEW_LIT(COLORED_CIO_FPRINTF_COLOR_SPECIAL_TYPE_NONE))) {
							// no-op, it's meant to be an option to disable color changes at runtime
							// with COLOR_FMT
						} else if(tstr_view_eq_view(
						              special_meaning,
						              TSTR_VIEW_LIT(
						                  COLORED_CIO_FPRINTF_COLOR_SPECIAL_TYPE_COLOR_FMT))) {
							// not allowed here
							errno = EINVAL;
							return -1;
						} else if(
						    tstr_view_eq_view(
						        special_meaning,
						        TSTR_VIEW_LIT(
						            COLORED_CIO_FPRINTF_COLOR_SPECIAL_TYPE_FPRINTF_CUSTOM_FMT))) {
							// not allowed here
							errno = EINVAL;
							return -1;
						} else {
							// invalid special marker
							errno = EINVAL;
							return -1;
						}
					} else {

						// normal color, just print

						if(tty) {

							// print the color
							int64_t result = fprintf_single_color(stream, color_info2);
							if(result < 0) {
								return result;
							}
							total_written += result;
						}
					}

				} else if(tstr_view_eq_view(
				              special_meaning,
				              TSTR_VIEW_LIT(
				                  COLORED_CIO_FPRINTF_COLOR_SPECIAL_TYPE_FPRINTF_CUSTOM_FMT))) {
					// we have a fprintf custom format command, get the next 2 arguments as
					// two void*, one for the function and one for the arg and call the function
					// with the arg, the special identifier for this has %p%p in it so that printf
					// doesn't complain, as we pass a a void* twice as custom formatter function adn
					// argument with the value (this is arther complicated, but thats the easiest
					// way to do this without global state or tritt or similar)

					void* formatter_raw = va_arg(args, void*);

#if defined(__GNUC__) && (!(defined(__clang__)))

					CustomFormatterFunction formatter = (((union {
						                                     CustomFormatterFunction fn;
						                                     void* data;
					                                     }){ .data = formatter_raw })
					                                         .fn);
#else
					CustomFormatterFunction formatter = (CustomFormatterFunction)formatter_raw;
#endif

					void* arg = va_arg(args, void*);

					tstr result = formatter(arg);

					if(tstr_is_null(&result)) {
						// error in custom formatter
						errno = EINVAL;
						return -1;
					}

					int64_t sub_result = fprintf(stream, TSTR_FMT, TSTR_FMT_ARGS(result));

					tstr_free(&result);

					if(sub_result < 0) {
						return sub_result;
					}
					total_written += sub_result;

				} else {
					// invalid special marker
					errno = EINVAL;
					return -1;
				}
			} else {

				// normal color, just print

				if(tty) {

					// print the color
					int64_t result = fprintf_single_color(stream, color_info);
					if(result < 0) {
						return result;
					}
					total_written += result;
				}
			}

			offs = i + 1;
		}
	}

	// if we have something left, print it
	if(offs != i) {
		// we need to do something
		tstr_view view = { .data = fmt + offs, .len = i - offs };
		int64_t result = fprintf_tstr_partial(stream, view, args);
		if(result < 0) {
			return result;
		}
		total_written += result;
	}

	va_end(args);
	return total_written;
}
