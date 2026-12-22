set(UNIT_TEST_SOURCES
  associativearray_test.cpp
  astro_test.cpp
  category_test.cpp
  constellation_test.cpp
  date_test.cpp
  depthpartition_test.cpp
  dsooctree_test.cpp
  greek_test.cpp
  kepler_test.cpp
  legacy_cmdparser_test.cpp
  loader_validation_test.cpp
  logger_test.cpp
  observer_time_test.cpp
  psf_test.cpp
  r128_test.cpp
  rendcontext_test.cpp
  resourcesystem_test.cpp
  stellarclass_test.cpp
  staroctree_test.cpp
  strnatcmp_test.cpp
  tokenizer_test.cpp)

list(APPEND UNIT_TEST_SOURCES unicode_test.cpp)

if(WIN32)
  list(APPEND UNIT_TEST_SOURCES winutil_test.cpp)
endif()

test_case(unit "${UNIT_TEST_SOURCES}")
