# The model, the entities and the files of a workspace. Qt Core only.
mp_add_library(mp_core LIBS Qt6::Core)

# The sample workspace, opened as :/sample.
file(GLOB_RECURSE sample_files CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/resources/sample/*")
if(sample_files)
    qt_add_resources(mp_core sample
        PREFIX /sample
        BASE "${PROJECT_SOURCE_DIR}/resources/sample"
        FILES ${sample_files})
endif()
