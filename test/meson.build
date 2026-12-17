
test('Search Engine test',
  executable('test-nemo-search-engine',
    [ 'test-nemo-search-engine.c' ],
    include_directories: [ rootInclude, ],
    dependencies: [ gtk, nemo_private ],
  ),
  args: []
)

test('Directory Async test',
  executable('test-nemo-directory-async',
    [ 'test-nemo-directory-async.c' ],
    include_directories: [ rootInclude, ],
    dependencies: [ gtk, nemo_private ],
  ),
  args: []
)

test('Copy test',
  executable('test-nemo-copy',
    [ 'test-copy.c', 'test.c' ],
    include_directories: [ rootInclude, ],
    dependencies: [ gtk, nemo_private ],
    c_args: nemo_definitions,
  ),
  args: []
)

test('Content Search test',
  executable('test-nemo-search-content',
    [ 'test-nemo-search-content.c' ],
    include_directories: [ rootInclude, ],
    dependencies: [ gtk, nemo_private ],
  ),
  args: []
)

test('Typeahead',
  executable('test-nemo-typeahead',
    'test-nemo-typeahead.c',
    include_directories: [ rootInclude ],
    dependencies: [ nemo_private ],
  )
)

test('Scroll views',
  executable('test-nemo-scroll-views',
    'test-nemo-scroll-views.c',
    include_directories: [ rootInclude ],
    dependencies: [ gtk ],
  )
)

test('Nemo history',
  executable('test-nemo-recent',
    'test-nemo-recent.c',
    include_directories: [ rootInclude ],
    dependencies: [ nemo_private ],
  ),
  depends: nemo_test_schemas,
  env: [
    'GSETTINGS_SCHEMA_DIR=' + join_paths(meson.project_build_root(), 'libnemo-private'),
  ],
)

test('Text viewers',
  executable('test-nemo-text-viewers',
    'test-nemo-text-viewers.c',
    include_directories: [ rootInclude ],
    dependencies: [ gio_unix, nemo_private ],
  ),
  depends: nemo_test_schemas,
  env: [
    'GSETTINGS_BACKEND=memory',
    'GSETTINGS_SCHEMA_DIR=' + join_paths(meson.project_build_root(), 'libnemo-private'),
  ],
)

test('Programs',
  executable('test-nemo-program',
    [ 'test-nemo-program.c', '../src/nemo-program.c' ],
    include_directories: [ rootInclude ],
    dependencies: [ gio ],
  )
)

test('Grouping',
  executable('test-nemo-grouping',
    [ 'test-nemo-grouping.c', '../src/nemo-grouping.c' ],
    include_directories: [ rootInclude ],
    dependencies: [ gio ],
    c_args: nemo_definitions,
  )
)

test('Network',
  executable('test-nemo-network',
    'test-nemo-network.c',
    include_directories: [ rootInclude ],
    dependencies: [ nemo_private ],
  ),
  env: ['GSETTINGS_BACKEND=memory', 'GIO_USE_VFS=local'],
)

test('Compare',
  executable('test-nemo-compare',
    'test-nemo-compare.c',
    include_directories: [ rootInclude ],
    dependencies: [ nemo_private ],
  ),
  env: ['GSETTINGS_BACKEND=memory', 'GIO_USE_VFS=local'],
  timeout: 90,
)

test('Applications',
  executable('test-nemo-applications',
    'test-nemo-applications.c',
    include_directories: [ rootInclude ],
    dependencies: [ nemo_private ],
  ),
  env: ['GSETTINGS_BACKEND=memory', 'GIO_USE_VFS=local'],
)

test('Canvas',
  executable('test-nemo-canvas',
    'test-nemo-canvas.c',
    include_directories: [ rootInclude ],
    dependencies: [ eel ],
  )
)
