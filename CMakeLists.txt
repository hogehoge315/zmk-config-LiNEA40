# Local encoder module; the ZMK app owns the HID input listener.
if(CONFIG_ZMK_POINTING)
  target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/behavior_encoder_inertia_scroll.c)
endif()
