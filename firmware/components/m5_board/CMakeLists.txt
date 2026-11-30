idf_component_register(
  SRCS "m5_board.cpp"
  INCLUDE_DIRS "include"
  PRIV_REQUIRES m5unified esp_system heap freertos
)
