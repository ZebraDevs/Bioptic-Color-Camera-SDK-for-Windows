
// ZebraCameraSDKSampleApplicationDlg.h : header file
//

#pragma once

#include "afxwin.h"

#include <GdiPlus.h>
using namespace Gdiplus;


#include <iostream>
#include <memory>
#include <vector>
#include <windows.h>
#include "device_manager.h"
#include "image_converter.h"
#include "zebra_camera.h"
#include "zebra_camera_manager.h"
#include "camera_bounding_box_factory.h"
#include "red_illumination_presence.h"

#pragma comment(lib, "device_manager.lib")
#pragma comment(lib, "zebracam.lib")
#pragma comment(lib, "image_converter.lib")

using namespace zebra;
using namespace zebra::camera_sdk;
using namespace zebra::image;
using namespace std;

// Target file format
enum class TargetFileFormat
{
	BMP,
	JPEG
};

// UVC property structure
struct UVCProperty
{
	int min_value{};
	int max_value{};
	int current_value{};
	int step_value{};
	bool auto_control_supported{};
	bool auto_control_on{};

};

// Image information
struct ImageInfo
{
	int width{};
	int height{};
	CString image_format;
	CString attrib_info;
	bool save_frames{};
	bool convert_to_BMP{};
	unsigned long image_size = 0;
	unsigned long padding = 0;
	BYTE* image_data = nullptr;
};


/***
Class:       CRender
Description: Image and Video Rendering helper class based on GDI+
***/
class CRender
{
	static constexpr long GLOBAL_MEM = 2 * 1024 * 1024; // 2MB
	CameraBoundingBoxDetectorInterface* frameProc;
	vector<BoundingBoxPoint> bounding_rect;
	bool save_background_ = true;
	bool detect_bounding_box_ = false;

public:

	CRender() : m_State(true), m_pGraphics(nullptr)
	{
		m_LargeInt.QuadPart = 0;
		frameProc = CameraImageProcessingFactory::CreateBoundingBoxDetector(BackgroundFilterType::kStatic);

		m_hGlobal = GlobalAlloc(GMEM_MOVEABLE | GMEM_NODISCARD, GLOBAL_MEM);
		if (m_hGlobal == nullptr)
		{
			m_State = false;
			return;
		}

		const HRESULT hr = CreateStreamOnHGlobal(m_hGlobal, TRUE, &m_pStrm);
		if (hr != S_OK || m_pStrm == nullptr)
		{
			m_State = false;
			m_pStrm = nullptr;
			return;
		}

		GdiplusStartupInput gdiplusStartupInput;
		const Status sta = GdiplusStartup(&m_gdiplusToken, &gdiplusStartupInput, nullptr);
		if (sta != Ok)
		{
			m_State = false;
			return;
		}
	}

	~CRender()
	{
		delete m_pGraphics;
		m_pGraphics = nullptr;

		GdiplusShutdown(m_gdiplusToken);

		if (m_pStrm != nullptr)
		{
			m_pStrm->Release();
			m_pStrm = nullptr;
		}

		if (m_hGlobal != nullptr)
		{
			GlobalFree(m_hGlobal);
			m_hGlobal = nullptr;
		}
	}

	void Attach(CStatic& ctrl)
	{
		ctrl.GetClientRect(&m_rcStatic);
		delete m_pGraphics;
		m_pGraphics = nullptr;

		m_pGraphics = new Graphics(ctrl.GetSafeHwnd());
		if (m_pGraphics == nullptr || m_pGraphics->GetLastStatus() != Ok)
		{
			delete m_pGraphics;
			m_pGraphics = nullptr;
			m_State = false;
		}
	}

	void Render(LPBYTE MediaBuffer, LONG BufferSize)
	{
		if (MediaBuffer == nullptr || BufferSize == 0)
		{
			std::cout << "Render() : Invalid Image data received..." << std::endl;
			return;
		}

		if (!m_State || m_pGraphics == nullptr || m_pStrm == nullptr)
		{
			return;
		}

		HRESULT hr = m_pStrm->Seek(m_LargeInt, STREAM_SEEK_SET, nullptr);
		if (hr != S_OK) return;

		hr = m_pStrm->Write(MediaBuffer, static_cast<ULONG>(BufferSize), nullptr);
		if (hr != S_OK) return;

		hr = m_pStrm->Seek(m_LargeInt, STREAM_SEEK_SET, nullptr);
		if (hr != S_OK) return;

		auto pImage = std::make_unique<Gdiplus::Image>(m_pStrm);
		if (pImage->GetLastStatus() != Ok)
		{
			return;
		}

		m_pGraphics->DrawImage(pImage.get(), 0, 0, m_rcStatic.Width(), m_rcStatic.Height());

		if (save_background_)
		{
			frameProc->SetBackgroundFrame(
				MediaBuffer,
				BufferSize,
				pImage->GetWidth(),
				pImage->GetHeight(),
				0);
			save_background_ = false;
		}
		else if (detect_bounding_box_)
		{
			const bool rect_found = frameProc->DetectBoundingBox(
				MediaBuffer,
				BufferSize,
				pImage->GetWidth(),
				pImage->GetHeight(),
				0,
				bounding_rect);

			if (rect_found)
			{
				Gdiplus::Pen penCurrent(Color::LimeGreen, 3);

				const int x_pos = static_cast<int>(
					(static_cast<float>(bounding_rect[0].x) / static_cast<float>(pImage->GetWidth())) *
					static_cast<float>(m_rcStatic.Width()));

				const int y_pos = static_cast<int>(
					(static_cast<float>(bounding_rect[0].y) / static_cast<float>(pImage->GetHeight())) *
					static_cast<float>(m_rcStatic.Height()));

				const int rect_width = static_cast<int>(
					(static_cast<float>(bounding_rect[3].x - bounding_rect[0].x) / static_cast<float>(pImage->GetWidth())) *
					static_cast<float>(m_rcStatic.Width()));

				const int rect_height = static_cast<int>(
					(static_cast<float>(bounding_rect[3].y - bounding_rect[0].y) / static_cast<float>(pImage->GetHeight())) *
					static_cast<float>(m_rcStatic.Height()));

				m_pGraphics->DrawRectangle(&penCurrent, x_pos, y_pos, rect_width, rect_height);
			}
		}
	}

	void ClearImage()
	{
		if (m_pGraphics != nullptr)
		{
			Color cc(212, 208, 200);
			m_pGraphics->Clear(cc);
		}
	}

	void SaveBackground()
	{
		save_background_ = true;
	}

	void DetectBoundingBox(bool detect_bounding_box)
	{
		detect_bounding_box_ = detect_bounding_box;
	}

private:

	bool m_State;
	HGLOBAL m_hGlobal{};
	ULONG_PTR m_gdiplusToken{};
	IStream* m_pStrm{};
	CRect m_rcStatic;
	Graphics* m_pGraphics;
	LARGE_INTEGER m_LargeInt{};

};

// class to Handle Continuous Image Events
class ContinuousImageEventHandler;

// class to Handle Snapshot Image Events
class SnapshotImageEventHandler;

// class to Handle Produce Image Events
class ProduceImageEventHandler;

// class to Handle Decode Image Events
class DecodeImageEventHandler;

// Class to handle decode session status change events
class DecodeSessionStatusChangeEventHandler;

// Class to handle Camera Issue Events
class CameraStreamStatusChangeEventHandler;

// class to Handle Firmware download Events
class FirmwareDownloadEventHandler;

// CZebraCameraSDKSampleApplicationDlg dialog
class CZebraCameraSDKSampleApplicationDlg : public CDialogEx, public DeviceAttachedListener, public DeviceDetachedListener
{
// Construction
public:
	CZebraCameraSDKSampleApplicationDlg(CWnd* pParent = nullptr);
	~CZebraCameraSDKSampleApplicationDlg() override;

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ZEBRACAMERASDKSAMPLEAPPLICATION_DIALOG };
#endif

	protected:
		void DoDataExchange(CDataExchange* pDX) override; // DDX/DDV support

// Implementation
protected:
	HICON m_hIcon;

	// Generated message map functions
	virtual BOOL OnInitDialog() override;
	afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
	afx_msg void OnPaint();
	BOOL PreTranslateMessage(MSG* pMsg) override;
	afx_msg HCURSOR OnQueryDragIcon();
	DECLARE_MESSAGE_MAP()

private:
	std::shared_ptr<ZebraCamera> camera_ = nullptr;
	std::vector<DeviceInfo> device_info_list_;
	DeviceInfo* selected_device_info_ = nullptr;
	bool b_UI_initialized_ = false;
	std::vector<uint8_t> image_buffer_;
	UVCProperty BrightnessPropValues{};
	UVCProperty ContrastPropValues{};
	UVCProperty SaturationPropValues{};
	UVCProperty SharpnessPropValues{};
	UVCProperty WhiteBalanceTempPropValues{};
	UVCProperty ExposurePropValues{};
	UVCProperty GammaPropValues{};
	UVCProperty GainPropValues{};
	UVCProperty BackLightCompPropValues{};
	UVCProperty WhiteBalanceComponentValues{};
	UVCProperty WhiteBalanceComponentRedValue{};
	UVCProperty WhiteBalanceComponentBlueValue{};

	TCHAR image_save_path_[MAX_PATH]{};

	std::unique_ptr<ContinuousImageEventHandler> continuous_image_event_handler_;
	std::unique_ptr<SnapshotImageEventHandler> snapshot_image_event_handler_;
	std::unique_ptr<ProduceImageEventHandler> produce_image_event_handler_;
	std::unique_ptr<DecodeImageEventHandler> decode_image_event_handler_;
	std::unique_ptr<DecodeSessionStatusChangeEventHandler> decode_session_status_change_event_handler_;
	std::unique_ptr<CameraStreamStatusChangeEventHandler> camera_stream_status_change_event_handler_;
	std::unique_ptr<FirmwareDownloadEventHandler> firmware_download_event_handler_;

	ZebraCameraManager camera_manager_;
	DeviceManager device_manager_;
	FileConverter converter_type_;
	TargetFileFormat target_file_format_ = TargetFileFormat::BMP;
	std::vector<FrameType> supported_frame_types_;
	int selected_frame_type_item = 0;

	CString m_edit_SerialNo_value_;
	CSliderCtrl m_slider_brightness_;
	int m_slider_brightness_value_{};
	CEdit m_edit_brightness_;
	CString m_edit_brightness_value_;

	CSliderCtrl m_slider_contrast_;
	int m_slider_contrast_value_{};
	CEdit m_edit_contrast_;
	CString m_edit_contrast_value_;

	CSliderCtrl m_slider_hue_;
	int m_slider_hue_value_{};
	CString m_edit_hue_value_;
	CEdit m_edit_hue_;

	CSliderCtrl m_slider_saturation_;
	int m_slider_saturation_value_{};
	CEdit m_edit_saturation_;
	CString m_edit_saturation_value_;

	CSliderCtrl m_slider_sharpness_;
	int m_slider_sharpness_value_{};
	CEdit m_edit_sharpness_;
	CString m_edit_sharpness_value_;

	CEdit m_edit_whitebalance_;
	CString m_edit_whitebalance_value_;
	CButton m_cbox_whitebalanceAuto_;
	BOOL m_cbox_whitebalanceAuto_value_{};

	CEdit m_edit_serialNo_;
	CEdit m_edit_modelnumber_;
	CString m_edit_modelnumber_value_;
	CEdit m_edit_dateofmanufacture_;
	CString m_edit_dateofmanufacture_value_;
	CEdit m_edit_dateofservice_;
	CString m_edit_dateofservice_value_;
	CEdit m_edit_dateoffirstprogram_;
	CString m_edit_dateoffirstprogram_value_;
	CEdit m_edit_firmwareversion_;
	CString m_edit_firmwareversion_value_;
	CEdit m_edit_hardwareversion_;
	CString m_edit_hardwareversion_value_;


	LRESULT OnUpdateData(WPARAM a, LPARAM b);
	LRESULT OnCameraAttached(WPARAM wparam, LPARAM lparam);
	LRESULT OnCameraDetached(WPARAM wparam, LPARAM lparam);
	LRESULT UpdateDecodeSessionStatusImage(WPARAM wparam, LPARAM lparam);

	void UpdateDataEx();

	CButton m_button_setdefaults_;
	CButton m_button_reboot_;
	CButton m_button_capture_;
	CButton m_check_illumination_capture_;


	CComboBox* m_combo_camera_list_ = nullptr;
	CComboBox* m_combo_illuminationMode_ = nullptr;
	CComboBox* m_combo_videoMode_ = nullptr;
	CComboBox* m_combo_imageFormat_ = nullptr;
	CComboBox* m_combo_powerUserMode_ = nullptr;
	CComboBox* m_combo_frame_types_ = nullptr;

	int m_selected_camera_list_index_{};
	std::string m_selected_camera_device_path_;

	CButton m_button_browse_;
	CButton m_button_save_;
	
	CButton m_check_autosaveimage_;
	BOOL m_check_autosaveimage_value_{};
	BOOL m_button_saveButtonPressed_{};

	CStatic m_static_displayimge_;
	CStatic m_picturecontrol_image_;

	CButton m_check_picklist_image_;
	BOOL m_check_picklist_image_value_{};

	CButton m_check_snapshot_image_event_;
	BOOL m_check_snapshot_image_event_value_{};

	CButton m_check_decode_image_event_;
	BOOL m_check_decode_image_event_value_{};

	CButton m_check_continuous_image_event_;
	BOOL m_check_continuous_image_event_value_{};

	CEdit m_edit_eventType_;
	CString m_edit_eventType_value_;
	CEdit m_edit_size_;
	CString m_edit_size_value_;
	CEdit m_edit_format_;
	CString m_edit_format_value_;
	CEdit m_edit_timestamp_;
	CString m_edit_timestamp_value_;

	CRender m_RenderEngine_;
	HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
	CBrush m_brush_;

	CEdit m_edit_saveLocation_;
	CString m_edit_saveLocation_value_;

	BOOL CheckSaveImageLocation();
	void ResetImageEventRegistration();

	CRITICAL_SECTION CriticalSection{};

	CButton m_check_white_balance_temp_auto_;
	BOOL m_check_white_balance_temp_auto_value_{};

	CEdit m_edit_fwFilePath_;
	CString m_edit_fwFilePath_value_;
	CButton m_button_fwFileBrowse_;
	CButton m_button_fwDownload_;
	CButton m_button_fwInstall_;
	CButton m_button_fwCancel_;
	CButton m_button_getFrame_;
	CProgressCtrl m_progressbar_fwDownload_;

	CEdit m_edit_exposure_;
	CString m_edit_exposure_value_;
	CSliderCtrl m_slider_exposure_;
	int m_slider_exposure_value_{};
	CButton m_check_exposure_auto_;
	BOOL m_check_exposure_auto_value_{};

	CEdit m_edit_imge_resolution_;
	CEdit m_edit_decode_data_;
	CString m_edit_image_resolution_value_;
	CString m_edit_decode_data_value_;

	CSliderCtrl m_slider_gamma_;
	CEdit m_edit_gamma_;
	int m_slider_gamma_value_{};
	CString m_edit_gamma_value_;

	CSliderCtrl m_slider_gain_;
	int m_slider_gain_value_{};
	CEdit m_edit_gain_;
	CString m_edit_gain_value_;

	CButton m_button_write_to_flash_;

	CSliderCtrl m_slider_backlight_comp_;
	int m_slider_backlight_comp_value_{};
	CEdit m_edit_backlight_comp_;
	CString m_edit_backlight_comp_value_;

	// White balance component - red slider
	CSliderCtrl m_slider_wb_component_red_;
	// White balance component red slider value
	int m_slider_wb_component_red_value_{};

	// White balance component - blue slider
	CSliderCtrl m_slider_wb_component_blue_;
	// White balance component blue slider value
	int m_slider_wb_component_blue_value_{};

	CEdit m_edit_wb_component_red_;
	CString m_edit_wb_component_red_value_;
	CString m_edit_wb_blue_temp_value_;
	CString m_edit_wb_red_temp_value_;
	CButton m_button_wbc_get_temp_;
	CButton m_button_wbc_set_temp_;
	CEdit m_edit_wb_blue_temp_;
	CEdit m_edit_wb_red_temp_;
	CEdit m_edit_log_;
	CString m_edit_log_value_;
	CButton m_button_clear_log_;
	BOOL m_button_clear_logButtonPressed_{};

	CButton m_button_load_config_;
	CButton m_button_retrieve_config_;

	CButton m_check_decode_session_status_change_event_;
	BOOL m_check_decode_session_status_change_event_value_{};

	CStatic m_device_awake_status_image_;
	CBitmap m_device_awake_bmp_;
	CBitmap m_device_sleep_bmp_;
	CBitmap m_device_awake_status_bmp_;

	BOOL m_check_detect_bounding_box_state_{};
	CButton m_check_error_event_;
	BOOL m_check_error_event_value_{};
	CButton m_check_red_illumination_event_;
	BOOL m_check_red_illumination_event_value_{};

	int last_received_frame{};
	string received_weight_data_;

	friend class ContinuousImageEventHandler;
	friend class SnapshotImageEventHandler;
	friend class ProduceImageEventHandler;
	friend class DecodeImageEventHandler;
	friend class DecodeSessionStatusChangeEventHandler;
	friend class CameraStreamStatusChangeEventHandler;
	friend class FirmwareDownloadEventHandler;

	afx_msg void OnBnClickedButtonWriteToFlash();
	afx_msg void OnBnClickedButtonwbget();
	afx_msg void OnBnClickedButtonwbset();
	afx_msg void OnBnClickedButtonSetdefaults();
	afx_msg void OnBnClickedButtonReboot();
	afx_msg void OnBnClickedButtonCapture();
	afx_msg void OnCbnSelchangeComboCameraList();
	afx_msg void OnBnClickedButtonLoadConfig();
	afx_msg void OnBnClickedButtonRetrieveConfig();
	afx_msg void OnBnClickedClear();
	afx_msg void OnCbnSelchangeComboImageFormat();
	afx_msg void OnBnClickedCheckExposureAuto();
	afx_msg void OnCbnSelchangeComboPowerUserMode();
	afx_msg void OnHScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar);
	afx_msg void OnCbnSelchangeComboVideoMode();
	afx_msg void OnBnClickedButtonFwDownload();
	afx_msg void OnBnClickedButtonFwInstall();
	afx_msg void OnBnClickedButtonFwCancel();
	afx_msg void OnBnClickedCheckAutoSaveImage();
	afx_msg void OnBnClickedCheckContinuousImageEvent();
	afx_msg void OnBnClickedCheckSnapshotImageEvent();
	afx_msg void OnBnClickedCheckProduceImageEvent();
	afx_msg void OnBnClickedCheckDecodeImageEvent();
	afx_msg void OnBnClickedCheckDecodeSessionStatusChangeEvent();
	afx_msg void OnBnClickedCheckErrorSessionStatusEvent();
	afx_msg void OnBnClickedCheckRedIlluminationStatusEvent();
	afx_msg void OnClose();
	afx_msg void OnBnClickedCheckWhitebalancetempAuto();
	afx_msg void OnCbnSelchangeComboIlluminationMode();
	afx_msg void OnCbnSelchangeComboFrametypes();
	afx_msg void OnBnClickedButtonFwBrowse();
	afx_msg void OnBnClickedButtonBrowse();
	afx_msg void OnBnClickedButtonSaveImage();

	void UpdateCameraDetails();
	void UpdateCameraProperties();
	void UpdateSliderControl(UVCProperty* propertyValue, CSliderCtrl* sliderCtrl, int* sliderValue, CString* sliderValueText, CButton* autoCheckCtrl, BOOL* autoValue);
	void UpdateCameraAdapter();
	void UpdateCameraList();
	void ClearData();
	void EnableDisableControls(BOOL enableFlag);
	void Attached(DeviceInfo info) override;
	void Detached(DeviceInfo info) override;
	void EnableCotrolOnPowerUserMode(bool flag);
	double WBFixedToDouble(uint16_t val);
	uint16_t WBDoubleToFixed(double val);
	void UpdateBrightness();
	void UpdateContrast();
	void UpdateSaturation();
	void UpdateSharpness();
	void UpdateWhitebalance();
	void UpdateExposure();
	void UpdateGamma();
	void UpdateGain();
	void UpdateBacklightCompensation();
	void CheckIlluminationMode();
	void CheckVideoMode();
	void CheckPowerUserMode();
	void ShowPropertyException(CString property_name, const std::exception& e);
	CString GetFileName(std::string temp_decode_data);
	void SetDeviceAwakeStatusImage(DecodeSessionStatus status);
	void UpdateCameraStreamStatusChanged(CameraStreamStatus status);
	void UpdateRedIlluminationStatusChanged(RedIllumination status);
	void LogCameraAssetInfo(const std::shared_ptr<ZebraCamera>& camera);
	void ShowImage(std::vector<uint8_t>& image, std::string decode_data, std::string weight, uint32_t width, uint32_t height, size_t size);
	void SaveImage(std::vector<uint8_t>* imageBuffer, CString file_name);
	void ExecuteRebootProcedures();
	void ChangeResolutionsCbEnableState();
	void HandleImage(ImageData& evdat, ImageFormat& format, std::string decode_data = "", std::string weight = "");
	zebra::image::FileConverter GetFileConverter(ImageFormat& format);
	void EventLog(const char* eventDescription);
	void EventLog(const char* eventDescription, int value);
	void ExecuteGetNextFrame();
	BOOL CheckDetectBoundingBoxEnableState();
	BOOL IsCameraReady();
	void HandleException(const CString& context, const std::exception& e);

public:
	BOOL m_detect_bounding_box_;
	bool critical_section_initialized_ = false;
	afx_msg void OnBnClickedCheckDetectBoundingBox();
	afx_msg void OnBnClickedButtonSetBackground();

	CButton m_check_detect_bounding_box_;
	CButton m_button_set_background_;

	// This holds the weight data value from the produe image event
	CEdit m_edit_weight_data;
	CString m_edit_weight_data_value;

	CEdit m_edit_camera_stream;
	CString m_edit_camera_stream_value;

	CEdit m_edit_red_illumination_status;
	CString m_edit_red_illumination_status_value;

	afx_msg void OnBnClickedNextImageButton();
};

// class to handle slider controls
template <typename T, CameraPropertyId ID>
class SliderControl
{
public:
	CSliderCtrl* m_slider_ctrl_;
	int* m_slider_value_;
	CEdit* m_edit_ctrl_;
	CString* m_edit_value_;
	CameraPropertyId propID_;
	Property<T, ID>* property_;
	PropertyAuto<T, ID>* propAuto_;
	int step_value_;

	SliderControl(CSliderCtrl* sctrl, int* svalue, CEdit* ectrl, CString* estr, Property<T, ID>* prop, CameraPropertyId propID, int step)
		: m_slider_ctrl_(sctrl)
		, m_slider_value_(svalue)
		, m_edit_ctrl_(ectrl)
		, m_edit_value_(estr)
		, propID_(propID)
		, property_(prop)
		, propAuto_(nullptr)
		, step_value_(step)
	{

	}

	SliderControl(CSliderCtrl* sctrl, int* svalue, CEdit* ectrl, CString* estr, PropertyAuto<T, ID>* prop, CameraPropertyId propID, int step)
		: m_slider_ctrl_(sctrl)
		, m_slider_value_(svalue)
		, m_edit_ctrl_(ectrl)
		, m_edit_value_(estr)
		, propID_(propID)
		, property_(nullptr)
		, propAuto_(prop)
		, step_value_(step)
	{

	}

	void HandleSliderControl(int prevValue);
	void HandleSliderControl(int prevValue, bool isAuto);
};

// class to Handle Continuous Image Events 
class ContinuousImageEventHandler : public ContinuousImageEventListener
{
public:
	explicit ContinuousImageEventHandler(CZebraCameraSDKSampleApplicationDlg* pdlg) : m_pDlg_(pdlg) {}
	void ImageReceived(ImageEventData ev, ImageEventMetaData evm) override;

private:
	CZebraCameraSDKSampleApplicationDlg* m_pDlg_;
};


// class to Handle Snapshot Image Events 
class SnapshotImageEventHandler : public SnapshotImageEventListener
{
public:
	explicit SnapshotImageEventHandler(CZebraCameraSDKSampleApplicationDlg* pdlg) : m_pDlg_(pdlg) {}
	void ImageReceived(ImageEventData ev, ImageEventMetaData evm) override;
	
private:
	CZebraCameraSDKSampleApplicationDlg* m_pDlg_;
};

// class to Handle Produce Image Events 
class ProduceImageEventHandler : public ProduceImageEventListener
{
public:
	explicit ProduceImageEventHandler(CZebraCameraSDKSampleApplicationDlg* pdlg) : m_pDlg_(pdlg) {}
	void ImageReceived(ImageEventData ev, ImageEventMetaData evm) override;
	
private:
	CZebraCameraSDKSampleApplicationDlg* m_pDlg_;
};

// class to Handle Produce Image Events
class DecodeImageEventHandler : public DecodeImageEventListener
{
public:
	explicit DecodeImageEventHandler(CZebraCameraSDKSampleApplicationDlg* pdlg) : m_pDlg_(pdlg) {}
	void ImageReceived(ImageEventData ev, ImageEventMetaData evm) override;
	
private:
	CZebraCameraSDKSampleApplicationDlg* m_pDlg_;
};

// Class to handle decode session status change events
class DecodeSessionStatusChangeEventHandler : public DecodeSessionStatusChangeEventListener
{
public:
	explicit DecodeSessionStatusChangeEventHandler(CZebraCameraSDKSampleApplicationDlg* dlg) : m_pDlg_(dlg) {}
	void DecodeSessionStatusChanged(DecodeSessionStatus status) override;

private:
	CZebraCameraSDKSampleApplicationDlg* m_pDlg_;
};

// Class to handle Camera Issue Events
class CameraStreamStatusChangeEventHandler : public CameraStreamStatusChangeEventListener
{
public:
	explicit CameraStreamStatusChangeEventHandler(CZebraCameraSDKSampleApplicationDlg* dlg) : m_pDlg_(dlg) {}
	void CameraStreamStatusChanged(CameraStreamStatus status) override;

private:
	CZebraCameraSDKSampleApplicationDlg* m_pDlg_;
};

// Class to handle firmware download events
class FirmwareDownloadEventHandler : public FirmwareDownloadEventListener
{
public:
	explicit FirmwareDownloadEventHandler(CZebraCameraSDKSampleApplicationDlg* dlg) : m_pDlg_(dlg) {}
	void EventReceived(FirmwareDownloadEventsArgs evargs) override;

private:
	CZebraCameraSDKSampleApplicationDlg* m_pDlg_;
};