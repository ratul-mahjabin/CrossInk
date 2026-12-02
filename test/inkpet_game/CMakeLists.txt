add_executable(InkPetGameTest
  InkPetGameTest.cpp
  ${REPO_ROOT}/src/inkpet/InkPetGame.cpp
)

# InkPetGame.cpp includes "util/CivilDate.h" the way firmware sources do.
target_include_directories(InkPetGameTest PRIVATE ${REPO_ROOT}/src)

target_link_libraries(InkPetGameTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(InkPetGameTest)
