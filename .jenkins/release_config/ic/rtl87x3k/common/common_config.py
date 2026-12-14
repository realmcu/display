# Copyright (c) 2026, Realtek Semiconductor Corporation
#
# SPDX-License-Identifier: LicenseRef-Realtek-5-Clause

release_package_config = {
    "sdk_package": {
        "src_files": [
            {
                "copy_from": "vcdj",
                "add_list": [
                    # ---- Build Glue ----
                    ("CMakeLists.txt", "driver/display/vcdj/CMakeLists.txt"),
                    ("Kconfig", "driver/display/vcdj/Kconfig"),

                    # ---- Public Headers ----
                    ("inc", "driver/display/vcdj/inc"),

                    # ---- VCDJ Driver Sources ----
                    ("src/common", "driver/display/vcdj/src/common"),
                    ("src/device/rtl87x3k", "driver/display/vcdj/src/device/rtl87x3k"),

                    # ---- VeriSilicon CtrlSW Sources ----
                    ("src/ctrlsw/vcdj_ctrlsw.c", "driver/display/vcdj/src/ctrlsw/vcdj_ctrlsw.c"),
                    ("src/ctrlsw/vcdj_ctrlsw.h", "driver/display/vcdj/src/ctrlsw/vcdj_ctrlsw.h"),
                ],
                "remove_list": [],
            }
        ],
    }
}
