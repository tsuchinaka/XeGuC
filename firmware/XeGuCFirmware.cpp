//  XeGuCFirmware: data kext with Intel's GuC 70 firmware (tgl_guc_70.bin from linux-firmware, unmodified; see
//  LICENSE.i915 and WHENCE). It publishes the binary in the IORegistry as an OSData (no copy) for XeGuC.kext.
//  Copyright (c) 2026 Rodrigo Lacerda Rangel Santos (this source, MIT). The firmware is Intel's (LICENSE.i915).
#include <IOKit/IOService.h>
#include <libkern/c++/OSData.h>
#include <libkern/c++/OSNumber.h>
#include <libkern/c++/OSString.h>
#include "xeguc_fw_blob.h"   // xeguc_fw_bin[], xeguc_fw_len, XEGUC_FW_SHA256
#include "xeguc_huc_blob.h"  // xeguc_huc_bin[], xeguc_huc_len, XEGUC_HUC_SHA256

class XeGuCFirmware : public IOService {
	OSDeclareDefaultStructors(XeGuCFirmware)
public:
	bool start(IOService *provider) override;
};
OSDefineMetaClassAndStructors(XeGuCFirmware, IOService)

bool XeGuCFirmware::start(IOService *provider) {
	if (!IOService::start(provider)) return false;
	// So confere o basico do cabecalho CSS (tipo 6, vendor 0x8086); a validacao completa e do XeGuC.
	uint32_t type = 0, vendor = 0, ver = 0;
	if (xeguc_fw_len >= 0x80) {
		__builtin_memcpy(&type, xeguc_fw_bin, 4);
		__builtin_memcpy(&vendor, xeguc_fw_bin + 0x10, 4);
		__builtin_memcpy(&ver, xeguc_fw_bin + 0x40, 4);
	}
	if (type != 6 || vendor != 0x8086) {
		setProperty("XeGuCFirmwareStatus", "BadHeader");
		registerService();
		return true;
	}
	if (auto d = OSData::withBytesNoCopy(const_cast<unsigned char *>(xeguc_fw_bin), xeguc_fw_len)) {
		setProperty("XeGuCFirmware", d);
		d->release();
	}
	setProperty("XeGuCFirmwareVersion", ver, 32);
	setProperty("XeGuCFirmwareSize", xeguc_fw_len, 32);
	setProperty("XeGuCFirmwareSha256", XEGUC_FW_SHA256);
	setProperty("XeGuCFirmwareStatus", "Ok");
	// HuC companion blob (optional XeGuC -wex-g15-huc bring-up; same CSS sanity).
	{
		uint32_t type = 0, vendor = 0, ver = 0;
		if (xeguc_huc_len >= 0x80) {
			__builtin_memcpy(&type, xeguc_huc_bin, 4);
			__builtin_memcpy(&vendor, xeguc_huc_bin + 0x10, 4);
			__builtin_memcpy(&ver, xeguc_huc_bin + 0x40, 4);
		}
		if (type != 6 || vendor != 0x8086) {
			setProperty("XeGuCHuCFirmwareStatus", "BadHeader");
		} else {
			if (auto d = OSData::withBytesNoCopy(const_cast<unsigned char *>(xeguc_huc_bin), xeguc_huc_len)) {
				setProperty("XeGuCHuCFirmware", d);
				d->release();
			}
			setProperty("XeGuCHuCFirmwareVersion", ver, 32);
			setProperty("XeGuCHuCFirmwareSize", xeguc_huc_len, 32);
			setProperty("XeGuCHuCFirmwareSha256", XEGUC_HUC_SHA256);
			setProperty("XeGuCHuCFirmwareStatus", "Ok");
		}
	}
	registerService();
	return true;
}
