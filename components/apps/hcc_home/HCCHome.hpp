#pragma once

#include "lvgl.h"
#include "esp_brookesia.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "usb/usb_host.h"
#include "usb/usb_helpers.h"
#include "HCCPairCredentials.hpp"
#include "HCCPairIdentity.hpp"
#include "HCCUSBTransport.hpp"
#include "HCCAdbClient.hpp"
#include "HCCFastbootClient.hpp"
#include "HCCEeprom.hpp"
#include "HCCPanicTypes.hpp"
#include "HCCPanicKBv1.hpp"
#include "HCCiPhoneDiagnostics.hpp"
#include "HCCAndroidDiagnostics.hpp"
#include "HCCAndroidApps.hpp"
class HCCHome : public ESP_Brookesia_PhoneApp {
private:
    enum class USBMode {
        NO_DEVICE,
        NORMAL,
        RECOVERY,
        DFU,
        PURPLE,
        ANDROID,
        ANDROID_FASTBOOT,
        ANDROID_DOWNLOAD,
        QUALCOMM_EDL,
        MTK_BOOTROM,
        UNKNOWN
    };

    enum class AndroidAction : uint8_t {
        None,
        Reboot,
        Recovery,
        Bootloader,
    };

    enum class USBStringDescriptorRequest {
        None,
        LangId,
        Serial,
    };

public:
    HCCHome();
    ~HCCHome() override = default;

    bool init(void) override;
    bool run(void) override;
    bool back(void) override;
    bool close(void) override;

private:
    static void onI2CClicked(lv_event_t *event);
    static void onUSBClicked(lv_event_t *event);
    static void usbClientTask(void *arg);
    static void onUSBClientEvent(const usb_host_client_event_msg_t *event_msg, void *arg);
    static void processUSBNewDevice(HCCHome *app);
    static void onUSBGetModeComplete(usb_transfer_t *transfer);
    static bool submitUSBGetMode(HCCHome *app);
    static void onUSBStringDescriptorComplete(usb_transfer_t *transfer);
    static bool submitUSBStringDescriptor(HCCHome *app, USBStringDescriptorRequest request,
                                          uint8_t string_index, uint16_t lang_id);
    static void failUSBStringDescriptorStartup(HCCHome *app, const char *reason);
    static bool handoffDevicePublicKeyToCredentials(void *context, const uint8_t *data, size_t length);
    static void consumeCompletedCredentialBundle(HCCHome *app);
    static void continueUSBMuxStartup(HCCHome *app);
    static bool findAppleUSBMuxInterface(HCCHome *app);
    static bool claimUSBInterface(HCCHome *app);
    static bool releaseUSBInterface(HCCHome *app);
    static bool closeUSBDevice(HCCHome *app);
    static USBMode detectUSBMode(uint16_t vid, uint16_t pid);
    static void describeNonAppleDevice(HCCHome *app, const usb_config_desc_t *config_desc,
                                       const usb_device_info_t &dev_info);
    static void startAndroidSession(HCCHome *app);
    static void applyAdbState(HCCHome *app);
    static void applyFastbootState(HCCHome *app);
    static void updateActionLabels(HCCHome *app);
    static bool requestAndroidAction(HCCHome *app, AndroidAction action);
    static void performAndroidAction(HCCHome *app, AndroidAction action);
    static void onBootloaderClicked(lv_event_t *event);
    static void onRebootClicked(lv_event_t *event);
    static void applyUSBResult(void *arg);
    // Dựng chuỗi _usb_info (Model/SN/.../Camera/Face ID/Pin) từ trạng thái transport hiện tại.
    static void buildUsbInfoRows(HCCHome *app);
    static void onModuleClicked(lv_event_t *event);
    static void onRffeClicked(lv_event_t *event);
    static void onSpmiClicked(lv_event_t *event);
    static void onLogicClicked(lv_event_t *event);
    // SÓNG I2C: xem SCL / SDA như máy hiện sóng (HCCI2CScopeView).
    static void onI2CScopeClicked(lv_event_t *event);
    static void onI2CScopeBack(lv_event_t *event);
    static void onI2CMonitorClicked(lv_event_t *event);
    static void onI2CMonitorBack(lv_event_t *event);
    static void onI2CRegClicked(lv_event_t *event);
    static void onI2CRegBack(lv_event_t *event);
    static void onI2CMapClicked(lv_event_t *event);
    static void onI2CMapBack(lv_event_t *event);
    static void *i2cBusForScope(void *user);
    static void *i2cBusForEeprom(void *user, bool swap);  // EEPROM: cho phép tự đảo SCL/SDA
    static void onBackClicked(lv_event_t *event);
    static void onRecoveryClicked(lv_event_t *event);
    static void onMdmClicked(lv_event_t *event);
    void showRestoreConfirm();
    static void onRestoreConfirm(lv_event_t*);
    static void onRestore27Clicked(lv_event_t*);
    lv_obj_t* _restore27_button_label=nullptr;
    static void onRestoreCancel(lv_event_t*);
    static void onRestoreDialogDeleted(lv_event_t*);
    static void onCaptureConfirm(lv_event_t*);
    lv_obj_t* _restore_dialog=nullptr;
    char _restore_serial[128]{};
    // IPHONE HARDWARE CHECK (trong màn USB HUB).
    static void onHardwareCheckClicked(lv_event_t *event);
    void showHardwareCheck();
    void updateHwCards();
    static void onHwRunFullClicked(lv_event_t *event);
    static void onHwCameraTestClicked(lv_event_t *event);
    static void startAndroidJob(HCCHome *app);
    static bool androidJobReady(HCCHome *app);
    // Guided camera test (TEST CAMERA): an overlay that walks the technician through every camera.
    static void requestCameraJob(HCCHome *app, const char *command);
    static void camWizardJobDone(HCCHome *app, bool ok);
    static void camWizardBeginStep(HCCHome *app);
    static void camWizardAfterProbe(HCCHome *app, const char *output);
    static void camWizardTap(HCCHome *app, int x, int y);
    static void camWizardWait(HCCHome *app);
    static void camWizardNext(HCCHome *app);
    static void camWizardFinish(HCCHome *app);
    static void camWizardShow(HCCHome *app, const char *status);
    static void camWizardClose(HCCHome *app);
    static void camWizardVerdict(HCCHome *app, int verdict);
    static void onCamWizardPass(lv_event_t *event);
    static void onCamWizardFail(lv_event_t *event);
    static void onCamWizardSkip(lv_event_t *event);
    static void onCamWizardClose(lv_event_t *event);
    static void onHwCardClicked(lv_event_t *event);
    static void onHwDialogCloseClicked(lv_event_t *event);
    static void onHwBackClicked(lv_event_t *event);
    static void applyAndroidDiagnostics(void *arg);
    void detachHwLabels();
    void detachUsbLabels();
    // Recovery-mode exit: send iBoot commands (setenv auto-boot true / saveenv / reboot).
    static bool submitRecoveryExitCommand(HCCHome *app);
    static void onRecoveryExitComplete(usb_transfer_t *transfer);

    static void onScanClicked(lv_event_t *event);

    static void scanTask(void *arg);
    void performScan();
    i2c_master_bus_handle_t _external_i2c_bus;
    bool _i2c_swapped = false;  // bus ngoài đang ở hướng đảo SCL/SDA?
    static void applyScanResult(void *arg);

    // EEPROM module: đọc EEPROM I2C và lưu bản dump ra thẻ SD.
    static void onEepromClicked(lv_event_t *event);
    static void onUartBBClicked(lv_event_t *event);  // tile BASEBAND -> màn UART baseband
    static void onNorFlashClicked(lv_event_t *event);  // tile NOR FLASH -> màn SPI NOR
    static void onEepromDumpClicked(lv_event_t *event);
    static void onEepromProgramClicked(lv_event_t *event);
    static void onEepromFileChanged(lv_event_t *event);
    static void onEepromRefreshClicked(lv_event_t *event);
    static void onEepromViewClicked(lv_event_t *event);
    static void onEepromDialogCloseClicked(lv_event_t *event);
    void populateEepromFileList();
    void showEeprom();
    void showBinaryDialog(const uint8_t *data, size_t len);
    static void eepromTask(void *arg);
    static void eepromProgramTask(void *arg);
    static void eepromViewTask(void *arg);
    void performEepromDump();
    void performEepromProgram();
    void performEepromView();
    void beginEepromOp(const char *status);
    static void applyEepromResult(void *arg);
    static void applyEepromView(void *arg);
    i2c_master_bus_handle_t ensureI2CBus(bool swap = false);

    // PANIC & AI ANALYZE module.
    static void onPanicClicked(lv_event_t *event);
    static void onPanicAnalyzeClicked(lv_event_t *event);
    static void onPanicFileChanged(lv_event_t *event);
    static void onPanicApiKeyClicked(lv_event_t *event);
    static void onPanicApiKeySaveClicked(lv_event_t *event);
    static void onPanicApiKeyCloseClicked(lv_event_t *event);
    // Xem nội dung RAW panic của file đang chọn.
    static void onPanicViewClicked(lv_event_t *event);
    static void onPanicViewCloseClicked(lv_event_t *event);
    // CONFIRM REPAIR / VERIFY (xây Verified KB từ sửa chữa thực tế).
    static void onConfirmRepairClicked(lv_event_t *event);
    static void onRepairSaveClicked(lv_event_t *event);
    static void onRepairVerifyClicked(lv_event_t *event);
    static void onRepairCloseClicked(lv_event_t *event);
    static void onRepairFieldFocused(lv_event_t *event);
    void openConfirmRepair();
    bool submitRepairCase(bool verified);
    void showPanic();
    void populatePanicFileList();
    // Đọc raw panic của mục đang chọn: từ RAM (mục "[RAM] ...") hoặc file SD.
    bool loadSelectedRaw(std::string &raw);
    // Layout mới: cập nhật panel chi tiết (thiết bị, mức độ lỗi, key panic string).
    void refreshPanicDetail();
    // Ô THÔNG TIN THIẾT BỊ: đời máy (tên thương mại + mã), iOS, SoC.
    void showPanicDeviceInfo(const ParsedPanic &parsed);
    static void onPanicListItemClicked(lv_event_t *event);
    static void onPanicListItemDeleted(lv_event_t *event);
    // Màn PANIC tự làm mới: timer so số thứ tự panic nhận qua Wi-Fi + trạng thái IP.
    static void onPanicPollTimer(lv_timer_t *timer);
    static void onPanicListDeleted(lv_event_t *event);
    void updatePanicUrlLabel();
    static void panicAnalyzeTask(void *arg);
    void performPanicAnalyze();
    static void applyPanicResult(void *arg);

    void requestUSBClientShutdown();

    void showHome();
    void showI2C();
    void showUSB();

    lv_obj_t *_screen;
    lv_obj_t *_previous_screen;

    lv_obj_t *_scan_status_label;
    lv_obj_t *_scan_result_label;
    lv_obj_t *_scan_button;

    lv_obj_t *_usb_status_label;
    lv_obj_t *_usb_info_label;
    lv_obj_t *_usb_info_label2;   // cột phải (panel DEVICE 2 cột)
    lv_obj_t *_usb_mode_label;

    usb_host_client_handle_t _usb_client;
    usb_device_handle_t _usb_device;
    TaskHandle_t _usb_client_task;
    bool _usb_client_registered;
    bool _usb_interface_claimed;
    uint8_t _usb_mux_interface;
    uint8_t _usb_mux_bulk_out;
    uint8_t _usb_mux_bulk_in;
    uint16_t _usb_mux_bulk_in_mps;
    volatile bool _usb_shutdown_requested;
    bool _usb_device_gone_pending;
    uint8_t _usb_new_device_address;
    bool _usb_new_device_pending;
    // Rising-edge guard so the encrypted-session info is rendered once per connection.
    bool _usb_session_reported;
    // Pin (GasGauge) đến bất đồng bộ sau session: guard để dựng lại _usb_info 1 lần khi có.
    bool _usb_battery_reported;
    // App closed while a device is still attached: defer client shutdown until it is removed,
    // so the host stack never frees a present device (which later aborts in the hub driver).
    bool _usb_close_pending;
    // Two-tap confirmation state for the RECOVERY action.
    bool _recovery_confirm_pending;
    uint32_t _recovery_confirm_tick;
    // Recovery-mode exit sequence state.
    volatile bool _recovery_exit_requested;
    bool _recovery_exit_active;
    uint8_t _recovery_exit_step;
    usb_transfer_t *_recovery_exit_transfer;
    lv_obj_t *_recovery_button_label;
    usb_transfer_t *_usb_get_mode_transfer;
    bool _usb_get_mode_pending;
    usb_transfer_t *_usb_string_descriptor_transfer;
    bool _usb_string_descriptor_pending;
    USBStringDescriptorRequest _usb_string_descriptor_request;
    uint8_t _usb_i_serial_number;
    uint32_t _usb_generation;
    uint32_t _usb_udid_generation;
    // USB string bLength is one byte: at most 126 UTF-16LE code units,
    // plus the optional 24-character normalization hyphen and trailing NUL.
    char _usb_udid[128];
    HCCPairIdentity _pair_identity;
    HCCPairCredentials _pair_credentials;
    HCCUSBTransport _usb_transport;
    // Android: ADB (normal mode) and fastboot (bootloader) clients.
    HCCAdbClient _adb;
    uint32_t _adb_state_seen = 0;
    HCCFastbootClient _fastboot;
    uint32_t _fastboot_state_seen = 0;
    // Set by the UI (after a confirming second tap), consumed by the USB client task.
    volatile AndroidAction _android_action_requested = AndroidAction::None;
    AndroidAction _android_confirm_action = AndroidAction::None;
    lv_obj_t *_bootloader_button_label = nullptr;
    lv_obj_t *_purple_button_label = nullptr;
    lv_obj_t *_reboot_button_label = nullptr;
    // ADB or fastboot interface found by describeNonAppleDevice().
    uint8_t _android_interface = 0;
    uint8_t _android_bulk_out = 0;
    uint8_t _android_bulk_in = 0;
    uint16_t _android_in_mps = 0;
    uint16_t _android_out_mps = 0;
    char _usb_desc_serial[48] = {};
    // Hardware Check UI state.
    lv_obj_t *_hw_sensors_status;
    lv_obj_t *_hw_faceid_status;
    lv_obj_t *_hw_baseband_status;
    lv_obj_t *_hw_battery_status;
    lv_obj_t *_hw_camera_status = nullptr;
    lv_obj_t *_hw_dialog;
    HCCiPhoneDiagnostics::FullResult _hw_result;
    bool _hw_has_result;
    // Android hardware check: result platform, UI request to the USB task, job progress.
    bool _hw_result_android = false;
    volatile bool _hw_android_requested = false;
    // Camera test jobs: the UI writes _cam_job_command, then sets the flag for the USB task.
    volatile bool _cam_job_requested = false;
    bool _hw_last_job_camera = false; // set by the USB task when it starts a job
    char _cam_job_command[1536] = {};
    // Quét app rác/spam (Android ADB): UI đặt cờ, USB task chạy job, async trả kết quả.
    volatile bool _apps_scan_requested = false;
    volatile bool _apps_uninstall_requested = false;
    volatile bool _apps_error = false;
    volatile int _apps_job = 0;          // 0 none, 1 list, 2 uninstall
    char _apps_uninstall_cmd[160] = {};
    std::vector<HCCAndroidApps::AppEntry> _apps;
    std::string _apps_pending_pkg;       // gói đang gỡ
    std::string _apps_note;              // dòng trạng thái sau gỡ
    lv_obj_t *_apps_list = nullptr;      // container cuộn danh sách
    lv_obj_t *_apps_status = nullptr;    // nhãn trạng thái
    // Đọc log lỗi Android (logcat qua ADB)
    volatile bool _log_requested = false;
    volatile int _log_job = 0;           // 0 none, 1 đang chạy
    volatile int _log_mode = 0;          // 0 = lỗi (*:E), 1 = crash buffer
    char _log_cmd[128] = {};
    lv_obj_t *_log_area = nullptr;       // nhãn nội dung log (trong vùng cuộn)
    lv_obj_t *_log_status = nullptr;
    lv_obj_t *_log_mode_lbl = nullptr;
    enum class CamWizardPhase : uint8_t {
        Idle,      // no test (or cancelled)
        Listing,   // reading the camera list
        Starting,  // step job running (phone time, camera app launch, UI probe)
        Tapping,   // tapping the switch-camera / zoom button found in the camera app
        Waiting,   // waiting for ĐẠT / LỖI / BỎ QUA
        Checking,  // reading camera errors since the step started
        Finishing, // camera app closed, building the result
        Done,
    };
    CamWizardPhase _cam_phase = CamWizardPhase::Idle;
    std::vector<HCCAndroidDiagnostics::CameraStep> _cam_steps;
    std::vector<HCCAndroidDiagnostics::CameraStepResult> _cam_results;
    size_t _cam_index = 0;
    int _cam_verdict = -1;
    std::string _cam_list_output;
    std::string _cam_step_time; // phone clock when the step began, for logcat -T
    std::string _cam_note;      // what the board did in the camera app this step, shown to the technician
    bool _cam_tapped_switch = false;
    bool _cam_zoom_tapped = false;
    lv_obj_t *_cam_panel = nullptr;
    lv_obj_t *_cam_title = nullptr;
    lv_obj_t *_cam_text = nullptr;
    lv_obj_t *_cam_status = nullptr;
    volatile bool _hw_android_start_failed = false;
    uint32_t _adb_job_seen = 0;
    lv_obj_t *_hw_session_label = nullptr;
    USBMode _usb_mode;
    uint16_t _usb_vid;
    uint16_t _usb_pid;
    char _usb_status[64];
    char _usb_info[640];

    volatile bool _scan_scanning;

    char _scan_result[512];
    char _scan_status[64];

    // EEPROM screen state.
    lv_obj_t *_eeprom_status_label;
    lv_obj_t *_eeprom_result_label;
    lv_obj_t *_eeprom_button;
    lv_obj_t *_eeprom_program_button;
    lv_obj_t *_eeprom_file_dropdown;
    lv_obj_t *_eeprom_dialog;
    // File trên thẻ SD đang chọn: đích khi ĐỌC, nguồn khi GHI.
    char _eeprom_file[64];
    // Buffer tạm giữ nội dung file để dựng hex dump trên luồng LVGL.
    uint8_t *_eeprom_view_buf;
    size_t _eeprom_view_len;

    // PANIC screen state.
    lv_obj_t *_panic_file_dropdown;
    lv_obj_t *_panic_status_label;
    lv_obj_t *_panic_url_label;
    lv_obj_t *_panic_analyze_button;
    lv_obj_t *_panic_error_label;
    lv_obj_t *_panic_cause_label;
    lv_obj_t *_panic_repair_label;
    lv_obj_t *_panic_conf_label;
    lv_obj_t *_panic_tier_label;
    lv_obj_t *_panic_apikey_dialog;
    lv_obj_t *_panic_apikey_input;
    lv_obj_t *_panic_keyboard;
    lv_obj_t *_panic_view_dialog;
    // CONFIRM REPAIR form.
    lv_obj_t *_repair_dialog;
    lv_obj_t *_repair_kb;
    lv_obj_t *_repair_model;
    lv_obj_t *_repair_sig;
    lv_obj_t *_repair_action;
    lv_obj_t *_repair_note;
    ParsedPanic _repair_parsed;
    // Panel layout mới (theo mockup).
    lv_obj_t *_pi_list;         // danh sách panic (trái)
    lv_obj_t *_pi_list_count;   // "(N)"
    lv_obj_t *_pi_model;
    lv_obj_t *_pi_ios;
    lv_obj_t *_pi_soc;
    lv_obj_t *_pi_file;
    lv_obj_t *_pi_sev;
    lv_obj_t *_pi_sevsub;
    lv_obj_t *_pi_keystr;
    lv_obj_t *_pi_cause;        // CHUỖI PHÂN TÍCH (KB V1)
    lv_obj_t *_pi_check;        // ĐO KIỂM / KIỂM TRA
    lv_obj_t *_pi_kb;           // ĐỐI CHIẾU VERIFIED / KB
    lv_obj_t *_pi_conclusion;   // KẾT LUẬN
    lv_obj_t *_pi_ai = nullptr; // (không còn trên màn chính: AI nằm trong chi tiết)
    lv_obj_t *_pi_conf = nullptr; // CONFIDENCE (khung kết luận)
    // ---- Layout Panic Analyzer mới (3 cột) ----
    lv_obj_t *_pi_ident = nullptr;   // Identifier (iPhone16,2)
    lv_obj_t *_pi_board = nullptr;   // Board (d84_esim)
    lv_obj_t *_pi_tag = nullptr;     // Tag (TAOJ)
    lv_obj_t *_pi_time = nullptr;    // Thời gian panic
    lv_obj_t *_pi_errtitle = nullptr;// tiêu đề lỗi lớn (SMC BSC failure)
    lv_obj_t *_pi_errsub = nullptr;  // phụ đề (SMC báo lỗi tại tag ...)
    lv_obj_t *_pi_target = nullptr;  // model target (d84_esim)
    lv_obj_t *_pi_info = nullptr;    // ghi chú (chưa có case VERIFIED ...)
    lv_obj_t *_pi_sensor_lbl[2] = {nullptr, nullptr};
    lv_obj_t *_pi_sensor_val[2] = {nullptr, nullptr};
    lv_obj_t *_pi_steps[4] = {nullptr, nullptr, nullptr, nullptr}; // khuyến nghị 1-4
    lv_obj_t *_panic_detail_dialog = nullptr; // XEM PHÂN TÍCH CHI TIẾT
    static void onPanicDetailClicked(lv_event_t *event);
    static void onPanicDetailCloseClicked(lv_event_t *event);
    // Đặt nullptr mọi con trỏ LVGL của các màn hình trước lv_obj_clean(_screen).
    void detachScreenObjects();
    // USB DISK (HCCUsbDisk): thẻ SD -> ổ USB trên máy tính qua cổng Type-C.
    lv_obj_t *_ud_state = nullptr;
    lv_obj_t *_ud_info = nullptr;
    lv_obj_t *_ud_btn = nullptr;
    lv_obj_t *_ud_btn_label = nullptr;
    lv_obj_t *_ud_files_btn = nullptr;
    static void onSdFilesClicked(lv_event_t *event);
    static void onSdFilesBack(lv_event_t *event);
    void showUsbDisk();
    void refreshUsbDisk();
    static void onUsbDiskClicked(lv_event_t *event);
    static void onUsbDiskToggle(lv_event_t *event);
    static void onUsbDiskBack(lv_event_t *event);
    static void onUsbDiskTimer(lv_timer_t *timer);
    static void onUsbDiskStateDeleted(lv_event_t *event);
    // QUÉT APP RÁC (Android): liệt kê app bên thứ 3, đánh dấu nghi ngờ, gỡ 1 chạm.
    void showAppScan();
    void rebuildAppList();
    static void applyAppsResult(void *arg);
    static void onAppScanClicked(lv_event_t *event);  // mở từ USB HUB
    static void onAppScanBack(lv_event_t *event);
    static void onAppRescan(lv_event_t *event);
    static void onAppUninstall(lv_event_t *event);
    // XEM LOG LỖI (Android logcat)
    void showAndroidLog();
    void requestAndroidLog();
    static void applyLogResult(void *arg);
    static void onAndroidLogClicked(lv_event_t *event);
    static void onLogBack(lv_event_t *event);
    static void onLogRefresh(lv_event_t *event);
    static void onLogModeToggle(lv_event_t *event);
    // CASE ĐÃ LƯU: xem các case XÁC NHẬN ĐÃ SỬA trên thẻ SD (kb/v1/cases + case cũ)
    lv_obj_t *_case_dialog = nullptr;
    lv_obj_t *_case_text = nullptr;   // nội dung case đang chọn
    lv_obj_t *_case_area = nullptr;   // vùng cuộn nội dung (cuộn về đầu khi chọn case khác)
    lv_obj_t *_case_sel_btn = nullptr;
    std::vector<size_t> _case_order;  // chỉ số trong _kb_cases, mới nhất trước
    static void onSavedCasesClicked(lv_event_t *event);
    static void onSavedCaseItemClicked(lv_event_t *event);
    static void onSavedCasesCloseClicked(lv_event_t *event);
    void showSavedCase(size_t order_index);
    void openSavedCases(size_t select = 0);
    void closeSavedCases();
    size_t _case_sel = 0;              // vị trí case đang chọn trong _case_order
    lv_obj_t *_case_confirm = nullptr; // hộp hỏi XOÁ CASE
    static void onSavedCaseDeleteClicked(lv_event_t *event);
    static void onSavedCaseDeleteConfirm(lv_event_t *event);
    static void onSavedCaseDeleteCancel(lv_event_t *event);
    lv_obj_t *_pi_detail;       // container cuộn chi tiết (để cuộn về đầu)
    ParsedPanic _pi_parsed;     // parse của file đang chọn (để hiện chi tiết)
    volatile bool _panic_busy;
    lv_timer_t *_panic_poll_timer = nullptr;
    // Parse của chữ AI chép từ ảnh panic (ghi ở task ANALYZE, đọc ở applyPanicResult).
    ParsedPanic _panic_img_parsed;
    bool _panic_img_parsed_ready = false;
    std::string _panic_img_parsed_file;  // panic ảnh đã được AI chép chữ (cho XÁC NHẬN ĐÃ SỬA)

    // ---- Knowledge Base V1 (BƯỚC 3) ----
    // Nạp ở luồng LVGL (showPanic / sau khi lưu case); task ANALYZE chỉ đọc.
    HCCKB::KnowledgeBase _kb;
    std::vector<HCCKB::CaseRecord> _kb_cases;
    bool _kb_loaded = false;
    // Chữ đã dựng cho các ô (task ANALYZE ghi, applyPanicResult hiện).
    // Basic Result (màn chính) + Technical Detail (nút XEM PHÂN TÍCH CHI TIẾT).
    std::string _kv_error, _kv_sig, _kv_hw, _kv_conf, _kv_steps, _kv_case, _kv_detail, _kv_ai;
    bool _kv_hw_confirmed = false, _kv_hw_known = false;
    HCCKB::Confidence _kv_conf_level = HCCKB::Confidence::None;
    void setKbPlaceholder(const char *text);
    void ensureKbLoaded(bool force = false);
    // Dựng chữ các ô KB cho panic đã parse. Trả true (và điền case_result) nếu có case khớp
    // MEDIUM trở lên -> không cần gọi AI.
    bool computeKbView(const ParsedPanic &parsed, PanicResult *case_result = nullptr);
    void showKbView();

    // Form XÁC NHẬN ĐÃ SỬA (hcc.case.v1).
    lv_obj_t *_rp_hw = nullptr, *_rp_comp = nullptr, *_rp_ref = nullptr, *_rp_comp_action = nullptr;
    lv_obj_t *_rp_busrail = nullptr, *_rp_m_point = nullptr, *_rp_m_type = nullptr, *_rp_m_before = nullptr;
    lv_obj_t *_rp_m_after = nullptr, *_rp_m_unit = nullptr, *_rp_resolved = nullptr, *_rp_days = nullptr;
    uint32_t _panic_seen_serial = 0;
    bool _panic_url_has_ip = false;
    char _panic_file[96];
    char _panic_status[96];
    PanicResult _panic_result;
    HCCEeprom::Config _eeprom_config;
    volatile bool _eeprom_busy;
    // Two-tap confirmation before writing EEPROM (SD -> EEPROM overwrites the chip).
    bool _eeprom_program_confirm_pending;
    uint32_t _eeprom_program_confirm_tick;
    char _eeprom_status[64];
    char _eeprom_result[256];
};
