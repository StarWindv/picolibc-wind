#
# SPDX-License-Identifier: BSD-3-Clause
#
# RISC-Wind semihost/OS layer: terminal output via MMIO and HALT on _exit.
#

wind_sources = []
foreach src : src_semihost_fake
  path = src.full_path()
  if not path.endswith('fake_io.c') and not path.endswith('fake_write.c') and not path.endswith('fake_exit.c') and not path.endswith('fake_close.c')
    wind_sources += src
  endif
endforeach

src_semihost += wind_sources
src_semihost += files('wind_io.c', 'wind_os.c', 'wind_exit.S', 'wind_close.c', 'wind_socket.c')
