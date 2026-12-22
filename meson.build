project('xfce-fan-control', 'c', version: '0.1.2', license: 'GPL-3.0-only',
  default_options: ['c_std=c11', 'warning_level=2', 'prefix=/usr'])

panel = dependency('libxfce4panel-2.0', version: '>=4.16')
gtk = dependency('gtk+-3.0')
subdir('po')
config = configuration_data()
helper_path = join_paths(get_option('prefix'), get_option('libexecdir'), 'xfce-fan-control-helper')
config.set_quoted('HELPER_PATH', helper_path)
config.set_quoted('GETTEXT_PACKAGE', 'xfce-fan-control')
config.set_quoted('LOCALEDIR', join_paths(get_option('prefix'), get_option('localedir')))
config.set('HELPER_PATH_RAW', helper_path)
configure_file(input: 'config.h.in', output: 'config.h', configuration: config)

shared_module('xfce4-fan-control', 'fan-control.c',
  dependencies: [panel, gtk],
  include_directories: include_directories('.'),
  install: true,
  install_dir: join_paths(get_option('libdir'), 'xfce4', 'panel', 'plugins'))

executable('xfce-fan-control-helper', 'fan-control-helper.c',
  install: true,
  install_dir: get_option('libexecdir'))

install_data('xfce4-fan-control.desktop',
  install_dir: join_paths(get_option('datadir'), 'xfce4', 'panel', 'plugins'))

install_data('icons/xfce4-fan-control.svg',
  install_dir: join_paths(get_option('datadir'), 'icons', 'hicolor', 'scalable', 'apps'))

configure_file(input: 'org.xfce.fan-control.policy.in',
  output: 'org.xfce.fan-control.policy', configuration: config,
  install_dir: join_paths(get_option('datadir'), 'polkit-1', 'actions'))
