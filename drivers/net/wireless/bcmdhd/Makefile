# SPDX-License-Identifier: GPL-2.0
#
# Unified 3-in-1 Broadcom bcmdhd driver (SDIO / PCIe / USB runtime switching)
# Single module target: bcmdhd.ko (when =m) or built-in bcmdhd.o (when =y).
#
# Copyright (C) 2023, Broadcom.
#

MODULE_NAME := bcmdhd

# Support both in-tree Kconfig (CONFIG_BCMDHD) and out-of-tree/DKMS builds
ifdef CONFIG_BCMDHD
	BCMDHD_BUILD_TARGET := $(CONFIG_BCMDHD)
else ifdef CONFIG_BCMDHD_SDIO
	BCMDHD_BUILD_TARGET := $(CONFIG_BCMDHD_SDIO)
else
	CONFIG_AP6XXX ?= m
	BCMDHD_BUILD_TARGET := $(CONFIG_AP6XXX)
endif

# Unified 3-in-1 mode: compile SDIO, PCIe, and USB backends into one binary
CONFIG_BCMDHD_UNIFIED ?= y
ifeq ($(CONFIG_BCMDHD_UNIFIED),y)
	CONFIG_BCMDHD_SDIO := y
	CONFIG_BCMDHD_PCIE := y
	CONFIG_BCMDHD_USB := y
endif

CONFIG_BCMDHD_OOB := y
CONFIG_BCMDHD_PROPTXSTATUS := y
CONFIG_DHD_USE_STATIC_BUF := y
CONFIG_BCMDHD_STATIC_BUF_IN_DHD := y
CONFIG_BCMDHD_AUTO_SELECT := y
CONFIG_BCMDHD_DEBUG := y
CONFIG_BCMDHD_TPUT := y
CONFIG_MACH_PLATFORM := y
CONFIG_BCMDHD_DTS := y

LINUXDIR  ?= /lib/modules/$(shell uname -r)/build
PWD       := $(shell pwd)
KVER      ?= $(shell uname -r)
MODDESTDIR = /lib/modules/$(KVER)/kernel/drivers/net/wireless/bcmdhd/
ARCH      ?= arm64

CONFIG_BCMDHD_FW_PATH    ?= "/lib/firmware/ap6275p/fw_bcmdhd.bin"
CONFIG_BCMDHD_NVRAM_PATH ?= "/lib/firmware/ap6275p/nvram.txt"
CONFIG_BCMDHD_CLM_PATH   ?= "/lib/firmware/ap6275p/clm_bcmdhd.blob"

DHDCFLAGS = -Wall -Wstrict-prototypes -Wno-date-time -Wno-strict-prototypes   \
	-Wno-uninitialized -Wno-unused-but-set-variable -Wno-address	      \
	-Dlinux -DLINUX -DBCMDRIVER -DBCMUTILS_ERR_CODES                      \
	-DBCMDONGLEHOST -DBCMDMA32 -DBCMFILEIMAGE                             \
	-DDHDTHREAD -DDHD_DEBUG -DSHOW_EVENTS -DGET_OTP_MAC_ENABLE            \
	-DWIFI_ACT_FRAME -DARP_OFFLOAD_SUPPORT -DSUPPORT_PM2_ONLY             \
	-DPKTPRIO_OVERRIDE                                                    \
	-DKEEP_ALIVE -DPKT_FILTER_SUPPORT -DDHDTCPACK_SUPPRESS                \
	-DDHD_DONOT_FORWARD_BCMEVENT_AS_NETWORK_PKT -DOEM_ANDROID             \
	-DMULTIPLE_SUPPLICANT -DTSQ_MULTIPLIER -DMFP -DDHD_8021X_DUMP         \
	-DPOWERUP_MAX_RETRY=0 -DIFACE_HANG_FORCE_DEV_CLOSE -DWAIT_DEQUEUE     \
	-DUSE_NEW_RSPEC_DEFS                                                  \
	-DWL_EXT_IAPSTA -DWL_ESCAN -DCCODE_LIST -DSUSPEND_EVENT               \
	-DKEY_INSTALL_CHECK                                                   \
	-DENABLE_INSMOD_NO_FW_LOAD

ifeq ($(CONFIG_BCMDHD_UNIFIED),y)
	DHDCFLAGS += -DBCMDHD_UNIFIED
endif

DHDOFILES = aiutils.o siutils.o sbutils.o                                 \
	bcmutils.o bcmwifi_channels.o bcmxtlv.o bcm_app_utils.o bcmstdlib_s.o \
	dhd_bus_ops.o                                                         \
	dhd_linux.o dhd_linux_platdev.o dhd_linux_sched.o dhd_pno.o           \
	dhd_common.o dhd_ip.o dhd_linux_wq.o dhd_custom_gpio.o                \
	bcmevent.o hndpmu.o linux_osl.o wldev_common.o wl_android.o           \
	dhd_debug_linux.o dhd_debug.o dhd_mschdbg.o dhd_dbg_ring.o            \
	hnd_pktq.o hnd_pktpool.o linux_pkt.o frag.o                           \
	dhd_linux_exportfs.o dhd_linux_pktdump.o linuxerrmap.o                \
	dhd_linux_tx.o dhd_linux_rx.o fwpkg_utils.o                           \
	dhd_config.o dhd_ccode.o wl_event.o wl_android_ext.o                  \
	wl_iapsta.o wl_escan.o wl_timer.o

ifneq ($(CONFIG_WIRELESS_EXT),)
	DHDOFILES += wl_iw.o
	DHDCFLAGS += -DSOFTAP -DWL_WIRELESS_EXT -DUSE_IW
endif
ifneq ($(CONFIG_CFG80211),)
	DHDOFILES += wl_cfg80211.o wl_cfgscan.o wl_cfgp2p.o
	DHDOFILES += wl_linux_mon.o wl_cfg_btcoex.o wl_cfgvendor.o
	DHDOFILES += dhd_cfg80211.o wl_cfgvif.o wl_roam.o
	DHDCFLAGS += -DWL_CFG80211 -DWLP2P -DWL_CFG80211_STA_EVENT
	DHDCFLAGS += -DWL_CFG80211_GON_COLLISION
	DHDCFLAGS += -DCONFIG_CFG80211_INTERNAL_REGDB
	DHDCFLAGS += -DWL_CAP_HE -DWL_6G_BAND -DWL_5P9G -DWL_P2P_6G
	DHDCFLAGS += -DWL11U
	DHDCFLAGS += -DWL_IFACE_COMB_NUM_CHANNELS
	DHDCFLAGS += -DCUSTOM_PNO_EVENT_LOCK_xTIME=10
	DHDCFLAGS += -DWL_SUPPORT_AUTO_CHANNEL
	DHDCFLAGS += -DWL_SUPPORT_BACKPORTED_KPATCHES
	DHDCFLAGS += -DESCAN_RESULT_PATCH -DESCAN_BUF_OVERFLOW_MGMT
	DHDCFLAGS += -DVSDB -DWL_CFG80211_VSDB_PRIORITIZE_SCAN_REQUEST
	DHDCFLAGS += -DWLTDLS -DMIRACAST_AMPDU_SIZE=8
	DHDCFLAGS += -DWL_VIRTUAL_APSTA -DSTA_MGMT -DSOFTAP_UAPSD_OFF
	DHDCFLAGS += -DWL_SOFTAP_ACS
	DHDCFLAGS += -DNUM_SCB_MAX_PROBE=3
	DHDCFLAGS += -DWL_SCB_TIMEOUT=10
	DHDCFLAGS += -DEXPLICIT_DISCIF_CLEANUP
	DHDCFLAGS += -DDHD_USE_SCAN_WAKELOCK
	DHDCFLAGS += -DSPECIFIC_MAC_GEN_SCHEME
	DHDCFLAGS += -DWL_IFACE_MGMT
	DHDCFLAGS += -DSUPPORT_RSSI_SUM_REPORT
	DHDCFLAGS += -DWLFBT -DWL_GCMP_SUPPORT -DWL_OWE -DWL_SAE_FT
	DHDCFLAGS += -DROAM_CHANNEL_CACHE -DDHD_LOSSLESS_ROAMING
	DHDCFLAGS += -DGTK_OFFLOAD_SUPPORT
	DHDCFLAGS += -DWL_CLIENT_SAE
	DHDCFLAGS += -DCONNECT_INFO_WAR -DWL_ROAM_WAR
	DHDCFLAGS += -DVNDR_IE_WAR
	DHDCFLAGS += -DRESTART_AP_WAR -DRXF0OVFL_REINIT_WAR
endif

# SDIO backend
ifneq ($(CONFIG_BCMDHD_SDIO),)
DHDCFLAGS += -DBCMSDIO -DMMC_SDIO_ABORT -DUSE_SDIOFIFO_IOVAR -DBCMLXSDMMC \
	-DBDC -DDHD_USE_IDLECOUNT -DCUSTOM_SDIO_F2_BLKSIZE=256               \
	-DBCMSDIOH_TXGLOM -DBCMSDIOH_TXGLOM_EXT -DBCMSDIOH_STATIC_COPY_BUF   \
	-DRXFRAME_THREAD -DDHDENABLE_TAILPAD -DSUPPORT_P2P_GO_PS             \
	-DBCMSDIO_RXLIM_POST -DBCMSDIO_TXSEQ_SYNC -DCONSOLE_DPC              \
	-DBCMSDIO_INTSTATUS_WAR -DMMC_HW_RESET
ifeq ($(CONFIG_BCMDHD_OOB),y)
	DHDCFLAGS += -DOOB_INTR_ONLY -DCUSTOMER_OOB -DHW_OOB
ifeq ($(CONFIG_BCMDHD_DISABLE_WOWLAN),y)
	DHDCFLAGS += -DDISABLE_WOWLAN
endif
else
	DHDCFLAGS += -DSDIO_ISR_THREAD
endif
DHDOFILES += bcmsdh.o bcmsdh_linux.o bcmsdh_sdmmc.o bcmsdh_sdmmc_linux.o \
	dhd_sdio.o
endif

# PCIe backend
ifneq ($(CONFIG_BCMDHD_PCIE),)
DHDCFLAGS += -DPCIE_FULL_DONGLE -DBCMPCIE
DHDCFLAGS += -DDONGLE_ENABLE_ISOLATION
DHDCFLAGS += -DDHD_LB -DDHD_LB_RXP -DDHD_LB_STATS -DDHD_LB_TXP
DHDCFLAGS += -DDHD_LB_PRIMARY_CPUS=0xF0 -DDHD_LB_SECONDARY_CPUS=0x0E
DHDCFLAGS += -DEAPOL_PKT_PRIO -DENABLE_DHD_GRO
DHDCFLAGS += -DDHD_SKIP_DONGLE_RESET_IN_ATTACH
DHDCFLAGS += -DDHD_DONGLE_TRAP_IN_DETACH
DHDCFLAGS += -DFORCE_DONGLE_RESET_IN_DEVRESET_ON
DHDCFLAGS += -DDHD_USE_COHERENT_MEM_FOR_RING
DHDCFLAGS += -DCHECK_TRAP_ROT
DHDCFLAGS += -DDHD_PACKET_TIMEOUT_MS=50 -DMAX_TX_TIMEOUT=50
ifeq ($(BCMDHD_BUILD_TARGET),y)
	DHDCFLAGS += -DWAKEUP_KSOFTIRQD_POST_NAPI_SCHEDULE
endif
ifeq ($(CONFIG_BCMDHD_OOB),y)
	DHDCFLAGS += -DCUSTOMER_OOB -DBCMPCIE_OOB_HOST_WAKE -DHW_OOB
endif
ifneq ($(CONFIG_PCI_MSI),)
	DHDCFLAGS += -DDHD_MSI_SUPPORT
endif
DHDOFILES += dhd_pcie.o dhd_pcie_linux.o pcie_core.o dhd_flowring.o \
	dhd_msgbuf.o dhd_linux_lb.o
endif

# USB backend
ifneq ($(CONFIG_BCMDHD_USB),)
DHDCFLAGS += -DUSBOS_TX_THREAD -DBCMDBUS -DBCMTRXV2 -DDBUS_USB_LOOPBACK -DBDC
DHDCFLAGS += -DBCM_REQUEST_FW
DHDCFLAGS += -DSHOW_LOGTRACE
DHDCFLAGS += -DWL_EXT_WOWL
ifneq ($(CONFIG_BCMDHD_REQUEST_FW),y)
	DHDCFLAGS += -DEXTERNAL_FW_PATH
endif
ifneq ($(CONFIG_BCMDHD_CUSB),)
	DHDCFLAGS += -DBCMUSBDEV_COMPOSITE
	CONFIG_BCMDHD_NO_POWER_OFF := y
endif
DHDOFILES += dbus.o dbus_usb.o dbus_usb_linux.o
endif

# CDC/BDC + WLFC protocol layer (shared by SDIO and USB)
ifneq ($(or $(CONFIG_BCMDHD_SDIO),$(CONFIG_BCMDHD_USB)),)
	DHDOFILES += dhd_cdc.o dhd_wlfc.o
endif

DHDCFLAGS += -DBUS_TYPE=\"\"

# PROPTXSTATUS (used at runtime by SDIO and USB; skipped for PCIe)
ifeq ($(CONFIG_BCMDHD_PROPTXSTATUS),y)
ifneq ($(or $(CONFIG_BCMDHD_SDIO),$(CONFIG_BCMDHD_USB)),)
	DHDCFLAGS += -DPROP_TXSTATUS -DPROPTX_MAXCOUNT
	DHDCFLAGS += -DLIMIT_BORROW -DBULK_DEQUEUE
endif
ifneq ($(CONFIG_CFG80211),)
	DHDCFLAGS += -DPROP_TXSTATUS_VSDB
endif
endif

ifeq ($(CONFIG_64BIT),y)
	DHDCFLAGS := $(filter-out -DBCMDMA32,$(DHDCFLAGS))
	DHDCFLAGS += -DBCMDMA64OSL
endif

DHDCFLAGS += -DANDROID_VERSION=0

# For Debug
ifeq ($(CONFIG_BCMDHD_DEBUG),y)
	DHDCFLAGS += -DDHD_ARP_DUMP -DDHD_DHCP_DUMP -DDHD_ICMP_DUMP
	DHDCFLAGS += -DDHD_DNS_DUMP -DDHD_TRX_DUMP
	DHDCFLAGS += -DTPUT_MONITOR
	DHDCFLAGS += -DCHECK_DOWNLOAD_FW
	DHDCFLAGS += -DPKT_STATICS
	DHDCFLAGS += -DKSO_DEBUG
endif

# For TPUT_IMPROVE
ifeq ($(CONFIG_BCMDHD_TPUT),y)
	DHDCFLAGS += -DDHD_TPUT_PATCH
	DHDCFLAGS += -DTCPACK_INFO_MAXNUM=40 -DTCPDATA_INFO_MAXNUM=40
ifneq ($(CONFIG_BCMDHD_SDIO),)
	DHDCFLAGS += -DDYNAMIC_MAX_HDR_READ
endif
ifneq ($(CONFIG_BCMDHD_PCIE),)
	DHDCFLAGS += -DDHD_LB_TXP_DEFAULT_ENAB
	DHDCFLAGS += -DSET_RPS_CPUS -DSET_XPS_CPUS
endif
endif

# For Module auto-selection
ifeq ($(CONFIG_BCMDHD_AUTO_SELECT),y)
	DHDCFLAGS += -DUPDATE_MODULE_NAME
ifneq ($(CONFIG_BCMDHD_SDIO),)
	DHDCFLAGS += -DGET_OTP_MODULE_NAME -DCOMPAT_OLD_MODULE
endif
endif

ifeq ($(BCMDHD_BUILD_TARGET),y)
	DHDCFLAGS += -DUSE_LATE_INITCALL_SYNC
	DHDCFLAGS += -DBCM_USE_PLATFORM_STRLCPY
endif
ifeq ($(BCMDHD_BUILD_TARGET),m)
	DHDCFLAGS += -DBCMDHD_MODULAR
	DHDCFLAGS += -DBOARD_MODULAR_INIT
endif

ifeq ($(CONFIG_MACH_PLATFORM),y)
	DHDOFILES += dhd_gpio.o
ifeq ($(CONFIG_BCMDHD_DTS),y)
	DHDCFLAGS += -DBCMDHD_DTS
endif
	DHDCFLAGS += -DCUSTOMER_HW -DDHD_OF_SUPPORT
ifeq ($(CONFIG_RFKILL_RK),y)
	DHDCFLAGS += -DCUSTOMER_HW_ROCKCHIP
endif
	DHDCFLAGS += -DBCM_USE_PLATFORM_STRLCPY
endif

ifneq ($(CONFIG_BCMDHD_PCIE),)
ifeq ($(CONFIG_PCIEASPM_ROCKCHIP_WIFI_EXTENSION),y)
	DHDCFLAGS += -DDHD_CONTROL_PCIE_ASPM_WIFI_TURNON
endif
endif

ifeq ($(CONFIG_BCMDHD_REQUEST_FW),y)
	DHDCFLAGS += -DDHD_LINUX_STD_FW_API
	DHDCFLAGS += -DDHD_REQUEST_FW_PATH
	DHDCFLAGS += -DDHD_FW_NAME="\"fw_bcmdhd.bin\""
	DHDCFLAGS += -DDHD_NVRAM_NAME="\"nvram.txt\""
	DHDCFLAGS += -DDHD_CLM_NAME="\"clm_bcmdhd.blob\""
	DHDCFLAGS += -DDHD_CONFIG_NAME="\"config.txt\""
else
	DHDCFLAGS += -DDHD_SUPPORT_VFS_CALL
ifeq ($(CONFIG_BCMDHD_FW_PATH),)
	DHDCFLAGS += -DCONFIG_BCMDHD_FW_PATH="\"/vendor/etc/firmware/fw_bcmdhd.bin\""
	DHDCFLAGS += -DCONFIG_BCMDHD_NVRAM_PATH="\"/vendor/etc/firmware/nvram.txt\""
	DHDCFLAGS += -DCONFIG_BCMDHD_CLM_PATH="\"/vendor/etc/firmware/clm_bcmdhd.blob\""
else
ifneq ($(KBUILD_EXTMOD),)
	DHDCFLAGS += -DCONFIG_BCMDHD_FW_PATH='$(CONFIG_BCMDHD_FW_PATH)'
ifneq ($(CONFIG_BCMDHD_NVRAM_PATH),)
	DHDCFLAGS += -DCONFIG_BCMDHD_NVRAM_PATH='$(CONFIG_BCMDHD_NVRAM_PATH)'
endif
ifneq ($(CONFIG_BCMDHD_CLM_PATH),)
	DHDCFLAGS += -DCONFIG_BCMDHD_CLM_PATH='$(CONFIG_BCMDHD_CLM_PATH)'
endif
endif
endif
	DHDCFLAGS += -DCONFIG_BCMDHD_CONFIG_PATH="\"/vendor/etc/firmware/config.txt\""
endif

# Unified static buffer allocation embedded directly in bcmdhd
ifeq ($(CONFIG_DHD_USE_STATIC_BUF),y)
ifeq ($(CONFIG_BCMDHD_STATIC_BUF_IN_DHD),y)
	DHDOFILES += dhd_static_buf.o
	DHDCFLAGS += -DDHD_STATIC_IN_DRIVER
else
	obj-m += dhd_static_buf.o
endif
	DHDCFLAGS += -DSTATIC_WL_PRIV_STRUCT -DENHANCED_STATIC_BUF
	DHDCFLAGS += -DCONFIG_DHD_USE_STATIC_BUF
ifneq ($(filter -DDHD_LOG_DUMP, $(DHDCFLAGS)),)
	DHDCFLAGS += -DDHD_USE_STATIC_MEMDUMP
endif
ifneq ($(filter -DDHD_FW_COREDUMP, $(DHDCFLAGS)),)
	DHDCFLAGS += -DDHD_USE_STATIC_MEMDUMP
endif
endif

BCMDHD_ROOT = $(src)
EXTRA_CFLAGS = $(DHDCFLAGS)
EXTRA_CFLAGS += -DDHD_COMPILED=\"$(BCMDHD_ROOT)\"
EXTRA_CFLAGS += -I$(BCMDHD_ROOT)/include/ -I$(BCMDHD_ROOT)/
EXTRA_CFLAGS += -I$(srctree)/$(src) -I$(srctree)/$(src)/include
EXTRA_CFLAGS += $(call cc-disable-warning, unused-but-set-variable)

ifeq ($(BCMDHD_BUILD_TARGET),m)
	EXTRA_LDFLAGS += --strip-debug
endif

obj-$(BCMDHD_BUILD_TARGET) += $(MODULE_NAME).o
$(MODULE_NAME)-objs := $(sort $(DHDOFILES))
ccflags-y := $(EXTRA_CFLAGS)

# Out-of-tree standalone build helpers (ignored during in-tree kbuild)
ifeq ($(KERNELRELEASE),)
all: bcmdhd

bcmdhd:
	$(MAKE) -C $(LINUXDIR) M=$(PWD) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) modules

clean:
	rm -rf *.o *.ko *.mod.c *~ .*.cmd *.o.cmd .*.o.cmd *.mod \
	Module.symvers modules.order .tmp_versions modules.builtin
endif
