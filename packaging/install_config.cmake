# Instala la configuración de ejemplo en MS_CONFIG_DIR sin sobrescribir la existente.
# monitorsys.conf: 0644 (legible por todos); smtp.conf: 0600 (solo root).
# file(INSTALL) ya antepone DESTDIR; la comprobación de existencia lo hace a mano.
set(ms_staged_dir "$ENV{DESTDIR}${MS_CONFIG_DIR}")

function(ms_install_config name)
  if(EXISTS "${ms_staged_dir}/${name}")
    message(STATUS "Se conserva la configuración existente: ${ms_staged_dir}/${name}")
  else()
    file(INSTALL "${MS_PACKAGING_DIR}/etc/${name}" DESTINATION "${MS_CONFIG_DIR}"
         FILE_PERMISSIONS ${ARGN})
  endif()
endfunction()

ms_install_config(monitorsys.conf OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
ms_install_config(smtp.conf OWNER_READ OWNER_WRITE)
