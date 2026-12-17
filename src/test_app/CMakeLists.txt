add_executable(tsf_diag main.cpp)
target_link_libraries(tsf_diag PRIVATE ole32 oleaut32 uuid)

add_executable(dbgmon dbgmon.cpp)

add_executable(symresolve symresolve.cpp)
target_link_libraries(symresolve PRIVATE dbghelp)

# The suggestion bar in a few states as one PNG, to look at it without typing.
add_executable(bar_shot bar_shot.cpp ../ui/candidate_window.h ../ui/candidate_window.cpp)
target_link_libraries(bar_shot PRIVATE gdiplus shcore)

add_executable(predictor_bench predictor_bench.cpp)
target_link_libraries(predictor_bench PRIVATE PredictiveInputPrediction)

# Package the artwork only when it changes. The tray embeds the checked-in icons.
add_executable(icon_gen icon_gen.cpp)
target_link_libraries(icon_gen PRIVATE gdiplus ole32)
