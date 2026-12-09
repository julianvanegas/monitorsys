# Aplica a un target las opciones de avisos, sanitizers y cobertura del proyecto.
function(ms_configure_target target)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${target} PRIVATE
      -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes
      -Wmissing-prototypes -Wpointer-arith -Wformat=2 -Wvla)
    if(MS_WERROR)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
    if(MS_SANITIZE)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    if(MS_COVERAGE)
      target_compile_options(${target} PRIVATE --coverage -O0)
      target_link_options(${target} PRIVATE --coverage)
    endif()
  endif()
endfunction()
