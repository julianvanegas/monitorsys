/* Anotaciones de compilador portables. */
#ifndef MS_CORE_COMPILER_H
#define MS_CORE_COMPILER_H

#if defined(__GNUC__) || defined(__clang__)
#define MS_PRINTF(fmt_index, args_index) __attribute__((format(printf, fmt_index, args_index)))
#else
#define MS_PRINTF(fmt_index, args_index)
#endif

#endif
