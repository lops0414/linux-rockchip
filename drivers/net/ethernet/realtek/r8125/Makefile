# SPDX-License-Identifier: GPL-2.0-only
#
# Realtek RTL8125 2.5GbE driver, imported from the vendor package
# realtek-r8125 9.018.00 (src/), so that a stock kernel build ships
# r8125.ko and no out-of-tree DKMS module is needed.

obj-$(CONFIG_R8125) += r8125.o

r8125-y := r8125_n.o rtl_eeprom.o rtltool.o r8125_dash.o

ccflags-y += -DCONFIG_SOC_LAN
ccflags-y += -DENABLE_DASH_SUPPORT
ccflags-y += -DCONFIG_R8125_NAPI
ccflags-y += -DCONFIG_R8125_VLAN
ccflags-y += -DCONFIG_ASPM
ccflags-y += -DENABLE_S5WOL
ccflags-y += -DENABLE_EEE
ccflags-y += -DENABLE_TX_NO_CLOSE
ccflags-y += -DENABLE_PAGE_REUSE
ccflags-y += -DENABLE_GIGA_LITE
