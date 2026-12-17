# Unit tests for src/prediction - see prediction_tests.cpp. Reads the word
# lists from bin\dictionaries and the cases straight from this directory,
# so editing suggestion_cases.txt needs no rebuild.
add_executable(prediction_tests prediction_tests.cpp ../src/common/update_manifest.cpp
    ../src/common/diagnostics.cpp ../src/common/background_writer.cpp ../src/common/language_state.cpp ../src/common/shortcuts.cpp ../src/common/app_exclusions.cpp
    ../src/common/logging.cpp ../src/tip/brake.cpp ../src/tray/installer_file.cpp
    ../src/common/typing_memory.cpp
    ../src/common/personal_language.cpp ../src/common/process_security.cpp)
target_link_libraries(prediction_tests PRIVATE PredictiveInputPrediction bcrypt shell32 crypt32)
target_compile_definitions(prediction_tests PRIVATE OC_MEMORY_TEST PI_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/")
add_dependencies(prediction_tests CopyResources)

add_executable(writing_dialogs writing_dialogs.cpp ../src/tray/writing_window.rc ../src/common/process_security.cpp)
target_compile_definitions(writing_dialogs PRIVATE OC_WRITING_TEST)
target_link_libraries(writing_dialogs PRIVATE PredictiveInputPrediction advapi32 user32)
add_test(NAME writing_dialogs COMMAND writing_dialogs)

add_executable(writing_storage writing_storage.cpp ../src/common/process_security.cpp)
target_compile_definitions(writing_storage PRIVATE OC_WRITING_TEST)
target_link_libraries(writing_storage PRIVATE PredictiveInputPrediction advapi32)
add_test(NAME writing_storage COMMAND writing_storage)

add_executable(writing_tests writing_tests.cpp)
target_link_libraries(writing_tests PRIVATE PredictiveInputPrediction)
add_dependencies(writing_tests CopyResources)
add_executable(mac_session_tests mac_session.cpp ../src/common/typing_memory.cpp)
target_compile_definitions(mac_session_tests PRIVATE OC_PROFILE_ONLY)
target_link_libraries(mac_session_tests PRIVATE PredictiveInputPrediction)
add_dependencies(mac_session_tests CopyResources)
add_test(NAME mac_session COMMAND mac_session_tests "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/dictionaries/")
add_test(NAME writing COMMAND writing_tests "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/dictionaries/")
