/* Resource ids shared by SnapRail.rc and the C sources. */
#pragma once

#define IDI_APP 1

#define IDD_SETTINGS 100

#define IDD_PAGE_GENERAL 110

#define IDC_AUTOSTART 120
#define IDC_TRAY 121
#define IDC_INI_PATH 122
#define IDC_OPEN_DIR 123
#define IDC_OPEN_INI 124
#define IDC_DEFAULTS 125 /* every page has its own reset button with this id */
#define IDC_DXGI 126
#define IDC_GDI 127
#define IDC_VERSION 129

#define IDC_LANG 132 /* the language list, and the labels that get their text from lang_text.h */
#define IDC_LANG_LABEL 133
#define IDC_TAGLINE 337
#define IDC_LICENSE 338

/* explicit per-row ids (resource scripts cannot do arithmetic reliably) */
#define IDC_HK_FIELD1 140

/* preferences: the update page */
#define IDC_U_VERSION 181
#define IDC_U_CHECK 182
#define IDC_U_STATUS 183
#define IDC_U_INSTALL 184
#define IDC_U_AUTO 185

/* preferences: the text recognition page */
#define IDC_O_STATE 187
#define IDC_O_INSTALL 188
#define IDC_O_REMOVE 189
#define IDC_O_BAR 190
#define IDC_O_STATUS 191
#define IDC_F_STATE 229
#define IDC_F_INSTALL 230
#define IDC_F_REMOVE 231
#define IDC_F_BAR 232
#define IDC_F_STATUS 233
#define IDC_O_BACKEND_LABEL 254
#define IDC_O_BACKEND 255
#define IDC_F_BACKEND_LABEL 256
#define IDC_F_BACKEND 257
#define IDR_FORMULA_ENGINE 246
#define IDR_FORMULA_ENGINE_LICENSE 247
#define IDR_MICROTEX_DLL 248
#define IDR_MICROTEX_ASSETS 249
#define IDR_MICROTEX_LICENSE 250
#define IDR_TINYXML2_LICENSE 251
#define IDR_OCR_ENGINE 252
#define IDR_OCR_ENGINE_LICENSE 253
#define IDC_Q_STATE 223
#define IDC_Q_INSTALL 224
#define IDC_Q_REMOVE 225
#define IDC_Q_BAR 226
#define IDC_Q_STATUS 227

/* preferences, more: ids that are free between the pages above and the installer */
#define IDC_PIN_TOP 192
#define IDC_PROJECT 193 /* the About page: opens the project's page */
#define IDC_EXIT_ASK 195
#define IDC_THEME 196
#define IDC_THEME_LABEL 197
#define IDC_RACK_TOP 241
#define IDC_RACK_BOTTOM 242
#define IDC_SAVE_LABEL 198 /* where files go and how they are named */
#define IDC_SAVE_DIR 199
#define IDC_SAVE_PICK 220
#define IDC_NAME_LABEL 320
#define IDC_NAME 321
#define IDC_ALSO_SAVE 244
#define IDC_PIN_TEXT 339
#define IDC_DETECT_LABEL 340 /* what a capture offers under the mouse */
#define IDC_DETECT 228
#define IDC_HK_FULLSCREEN 341 /* the hotkeys step aside for a full-screen program and for the ones listed */

/* the list of programs the hotkeys step aside for (settings.c), and its text */

/* the question before a capture is left (main.c) */
#define IDD_LEAVE 114
#define IDC_L_TEXT 221
#define IDC_L_ASK 222

/* installer */
#define IDD_SETUP 200
#define IDC_S_TITLE 201
#define IDC_S_SUB 202
#define IDC_S_PATH 203
#define IDC_S_AUTOSTART 204
#define IDC_S_OCR 205
#define IDC_S_BROWSE 206
#define IDR_APP_EXE 210
#define IDR_APP_COM 211
#define IDR_APP_QR 212
#define IDR_QR_LICENSE 213
#define IDR_TRANSLATE_ENGINE 214
#define IDR_TRANSLATE_LICENSE 215
#define IDR_TRANSLATE_AVX2_ENGINE 216
#define IDR_TRANSLATE_VULKAN_ENGINE 217
#define IDR_TRANSLATE_MODEL 218
#define IDR_FORMULA_MODEL 258
#define IDR_FORMULA_CRISPEMBED 259
#define IDR_FORMULA_GGML 260
#define IDR_FORMULA_GGML_BASE 261
#define IDR_FORMULA_GGML_CPU 262
#define IDR_FORMULA_VCRUNTIME140 263
#define IDR_FORMULA_VCRUNTIME140_1 264
#define IDR_FORMULA_MSVCP140_1 265
#define IDR_FORMULA_MSVCP140 266
#define IDR_FORMULA_APACHE_LICENSE 267
#define IDR_FORMULA_CRISPEMBED_LICENSE 268
#define IDR_FORMULA_NOTICE_MARKER 269
#define IDR_FORMULA_NOTICE_SHEENBIDI 270
#define IDR_FORMULA_NOTICE_TELEOCR 271
#define IDR_OPUSMT_LICENSE 272
#define IDR_OPUSMT_NOTICE 273
#define IDR_PATCH_OCR_DET 274
#define IDR_PATCH_OCR_REC 275
#define IDR_PATCH_OCR_NOTICE 276
#define IDR_PATCH_OCR_AVX2 277
#define IDR_PATCH_OCR_VULKAN 278
#define IDR_PATCH_FORMULA_AVX2 279
#define IDR_PATCH_FORMULA_VULKAN 280
#define IDR_PATCH_GGML_AVX2 281
#define IDR_PATCH_GGML_BASE_AVX2 282
#define IDR_PATCH_GGML_CPU_AVX2 283
#define IDR_PATCH_GGML_VULKAN 284
#define IDR_PATCH_GGML_BASE_VULKAN 285
#define IDR_PATCH_GGML_CPU_VULKAN 286
#define IDR_PATCH_GGML_GPU_VULKAN 287

#define IDC_PIPETTE 301

#define IDC_EXIT_ASK_LABEL 322
#define IDC_OPEN_CAPTURE 323
#define IDC_APP_NAME 324
#define IDC_APP_TITLE 325
#define IDC_REC_DIR 326
#define IDC_REC_PICK 327

#define IDD_SIZE 117
#define IDC_SZ_POS 328
#define IDC_SZ_X 329
#define IDC_SZ_Y 330
#define IDC_SZ_SIZE 331
#define IDC_SZ_W 332
#define IDC_SZ_H 333
#define IDC_SZ_PRESET_LABEL 334
#define IDC_SZ_PRESET 335
#define IDC_SZ_BY 336
