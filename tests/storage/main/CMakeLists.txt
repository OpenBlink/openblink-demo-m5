set(core "${CMAKE_CURRENT_LIST_DIR}/../../../managed_components/openblink__openblink")
idf_component_register(
    SRCS main.c ../../../src/app/storage.c "${core}/src/openblink.c" "${core}/src/protocol.c"
    PRIV_INCLUDE_DIRS ../../../src/app ../../../src/drv "${core}/include"
    PRIV_REQUIRES nvs_flash)
