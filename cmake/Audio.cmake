add_library(sms_audio STATIC "${CMAKE_SOURCE_DIR}/src/platform/audio_dsp.cpp")
target_include_directories(sms_audio PRIVATE "${CMAKE_SOURCE_DIR}/src")
target_link_libraries(sms_audio PUBLIC sms_headers starlet::os starlet::ar starlet::ai starlet::dsp starlet::dsp_recording
  Threads::Threads)
target_compile_options(sms_audio PRIVATE -ffunction-sections -fdata-sections -fno-pie -ffp-contract=off)
