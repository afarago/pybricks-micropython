// SPDX-License-Identifier: MIT
// Copyright (c) 2022 The Pybricks Authors

#define PBDRV_CONFIG_BATTERY                                (1)
#define PBDRV_CONFIG_BATTERY_TEST                           (1)

#define PBDRV_CONFIG_BLOCK_DEVICE                           (1)
#if defined(__EMSCRIPTEN__) || defined(__APPLE__)
// Match SPIKE Prime / Robot Inventor Hub RAM size (272 KB)
#define PBDRV_CONFIG_BLOCK_DEVICE_RAM_SIZE                  ((256 + 16) * 1024)
#define PBDRV_CONFIG_BLOCK_DEVICE_TEST                      (1)
#else
#define PBDRV_CONFIG_BLOCK_DEVICE_RAM_SIZE                  (1 * 1024 * 1024)
#define PBDRV_CONFIG_BLOCK_DEVICE_VIRTUAL                   (1)
#define PBDRV_CONFIG_BLOCK_DEVICE_VIRTUAL_SIZE              (1 * 1024 * 1024 * 3 / 4)
#endif

// Use Bluetooth simulation locally.
#if !defined(PBDRV_CONFIG_RUN_ON_CI) && !defined(__EMSCRIPTEN__)
#define PBDRV_CONFIG_BLUETOOTH                              (1)
#define PBDRV_CONFIG_BLUETOOTH_LE                           (1)
#define PBDRV_CONFIG_BLUETOOTH_INQUIRY                      (1)
#define PBDRV_CONFIG_BLUETOOTH_CLASSIC_HID                  (1)
#define PBDRV_CONFIG_BLUETOOTH_CLASSIC_HOST                 (1)
// BTstack has no bonding store of its own, so the link keys are kept in
// pbsys settings. Chips that keep their own, like the NXT BlueCore, do not
// set this.
#define PBDRV_CONFIG_BLUETOOTH_CLASSIC_BONDS               (1)
// Peer-to-peer messaging, so two virtual hubs on two USB dongles can stand in
// for two EV3 bricks.
#define PBDRV_CONFIG_BLUETOOTH_PEER                         (1)
#define PBDRV_CONFIG_BLUETOOTH_PEER_MAX_PEERS               (7)
#define PBDRV_CONFIG_BLUETOOTH_MAX_MTU_SIZE                 515
#define PBDRV_CONFIG_BLUETOOTH_NUM_PERIPHERALS              (2)
#define PBDRV_CONFIG_BLUETOOTH_BTSTACK                      (1)
#define PBDRV_CONFIG_BLUETOOTH_BTSTACK_NUM_LE_HOSTS         (1)
#define PBDRV_CONFIG_BLUETOOTH_BTSTACK_POSIX                (1)
#endif // PBDRV_CONFIG_RUN_ON_CI

#define PBDRV_CONFIG_HUB_KIND                               (PBIO_PYBRICKS_HUB_KIND_PRIME)
#define PBDRV_CONFIG_HUB_VARIANT                            (0x0000)

#define PBDRV_CONFIG_BUTTON                                 (1)
#define PBDRV_CONFIG_BUTTON_VIRTUAL                         (1)

#define PBDRV_CONFIG_CLOCK                                  (1)
// Wall clock even when RUN_ON_CI (no Bluetooth). The test clock races
// motor moves many times faster than real time, which is wrong for lego-ghost-hub.
#define PBDRV_CONFIG_CLOCK_LINUX                            (1)

#define PBDRV_CONFIG_COUNTER                                (1)

#define PBDRV_CONFIG_LED                                    (1)
#define PBDRV_CONFIG_LED_NUM_DEV                            (1)
#define PBDRV_CONFIG_LED_VIRTUAL                            (1)

#define PBDRV_CONFIG_LED_ARRAY                              (1)
#define PBDRV_CONFIG_LED_ARRAY_NUM_DEV                      (1)
#define PBDRV_CONFIG_LED_ARRAY_VIRTUAL                      (1)
#define PBDRV_CONFIG_LED_ARRAY_VIRTUAL_SIZE                 (5)

#define PBDRV_CONFIG_DISPLAY                                (1)
#define PBDRV_CONFIG_DISPLAY_VIRTUAL                        (1)
#define PBDRV_CONFIG_DISPLAY_NUM_COLS                       (178)
#define PBDRV_CONFIG_DISPLAY_NUM_ROWS                       (128)

#define PBDRV_CONFIG_GPIO                                   (1)
#define PBDRV_CONFIG_GPIO_VIRTUAL                           (1)

#define PBDRV_CONFIG_MOTOR_DRIVER                           (1)
#define PBDRV_CONFIG_MOTOR_DRIVER_NUM_DEV                   (6)
#define PBDRV_CONFIG_MOTOR_DRIVER_VIRTUAL_SIMULATION        (1)
// Device types come from LEGO_GHOST_HUB_PORTS (lego-ghost-hub), not platform_data.type_id.
#define PBDRV_CONFIG_LEGO_GHOST_HUB_PORTS                          (1)

#define PBDRV_CONFIG_IMU                                    (1)
#define PBDRV_CONFIG_IMU_VIRTUAL                            (1)

#define PBDRV_CONFIG_HAS_PORT_A (1)
#define PBDRV_CONFIG_HAS_PORT_B (1)
#define PBDRV_CONFIG_HAS_PORT_C (1)
#define PBDRV_CONFIG_HAS_PORT_D (1)
#define PBDRV_CONFIG_HAS_PORT_E (1)
#define PBDRV_CONFIG_HAS_PORT_F (1)

#define PBDRV_CONFIG_RPROC                                  (1)
#define PBDRV_CONFIG_RPROC_VIRTUAL                          (1)

#define PBDRV_CONFIG_USB                                    (1)
#define PBDRV_CONFIG_USB_SIMULATION                         (1)
#define PBDRV_CONFIG_USB_MFG_STR                            u"Pybricks"
#define PBDRV_CONFIG_SOUND_DEFAULT_VOLUME                   (100)
