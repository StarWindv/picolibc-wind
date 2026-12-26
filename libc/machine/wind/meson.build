#
# SPDX-License-Identifier: BSD-3-Clause
#
# RISC-Wind machine-specific libc support.
#

srcs_machine = [
  'setjmp.S',
  'softfloat_core.c',
  'softfloat.c',
  'multi3.c',
]

foreach params : lib_variants
  target = params['name']
  target_dir = params['dir']
  target_c_args = params['c_args']
  set_variable('lib_machine' + target,
    static_library('machine' + target,
      srcs_machine,
      pic: params['pic'],
      include_directories: inc,
      c_args: target_c_args + c_args + arg_fnobuiltin + arg_fnolto))
endforeach
