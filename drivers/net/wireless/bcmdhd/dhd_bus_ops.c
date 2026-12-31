/*
 * Unified runtime bus & protocol dispatch layer for 3-in-1 bcmdhd
 * (SDIO / PCIe / USB single-module runtime switching).
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#include <typedefs.h>
#include <osl.h>
#include <linux/module.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <bcmutils.h>
#include <dngl_stats.h>
#include <dhd.h>
#include <dhd_bus.h>
#include <dhd_proto.h>
#include <dhd_dbg.h>
#include <dhd_bus_ops.h>

/* Single shared definition (previously duplicated in dhd_sdio.c and dhd_pcie.c) */
int dhd_dongle_ramsize;

/* Runtime bus_mode module parameter: auto (default), sdio, pcie, usb */
static char *bus_mode = "auto";
module_param(bus_mode, charp, 0444);
MODULE_PARM_DESC(bus_mode, "Bus backend mode: auto (default), sdio, pcie, usb");

/* Bitmask of bus drivers currently registered with Linux bus cores */
static unsigned int dhd_registered_bus_mask;

#define DHD_BUS_MAX_INSTANCES 8

struct dhd_bus_inst_entry {
	struct dhd_bus *bus;
	dhd_bus_type_t type;
	const struct dhd_bus_ops *ops;
};

static DEFINE_SPINLOCK(dhd_bus_inst_lock);
static struct dhd_bus_inst_entry dhd_bus_inst_table[DHD_BUS_MAX_INSTANCES];
/* Fast-path cache for the common single-adapter case */
static struct dhd_bus *dhd_bus_fast_inst;
static const struct dhd_bus_ops *dhd_bus_fast_ops;
static dhd_bus_type_t dhd_bus_fast_type;

dhd_bus_mode_t
dhd_get_bus_mode(void)
{
	if (!bus_mode || !strcmp(bus_mode, "auto"))
		return DHD_BUS_MODE_AUTO;
	if (!strcmp(bus_mode, "sdio"))
		return DHD_BUS_MODE_SDIO;
	if (!strcmp(bus_mode, "pcie"))
		return DHD_BUS_MODE_PCIE;
	if (!strcmp(bus_mode, "usb"))
		return DHD_BUS_MODE_USB;

	DHD_ERROR(("%s: unknown bus_mode '%s', falling back to 'auto'\n",
		__func__, bus_mode));
	return DHD_BUS_MODE_AUTO;
}

const char *
dhd_bus_type_str(dhd_bus_type_t type)
{
	switch (type) {
	case DHD_BUS_TYPE_SDIO:
		return "sdio";
	case DHD_BUS_TYPE_PCIE:
		return "pcie";
	case DHD_BUS_TYPE_USB:
		return "usb";
	default:
		return "none";
	}
}

void
dhd_bus_mark_registered(dhd_bus_type_t type, bool registered)
{
	if (type == DHD_BUS_TYPE_NONE)
		return;
	if (registered)
		dhd_registered_bus_mask |= (1U << type);
	else
		dhd_registered_bus_mask &= ~(1U << type);
}

bool
dhd_bus_is_registered(dhd_bus_type_t type)
{
	if (type == DHD_BUS_TYPE_NONE)
		return FALSE;
	return (dhd_registered_bus_mask & (1U << type)) != 0;
}

void
dhd_bus_inst_register(struct dhd_bus *bus, dhd_bus_type_t type,
	const struct dhd_bus_ops *ops)
{
	unsigned long flags;
	int i, free_slot = -1;

	if (!bus || !ops)
		return;

	spin_lock_irqsave(&dhd_bus_inst_lock, flags);
	for (i = 0; i < DHD_BUS_MAX_INSTANCES; i++) {
		if (dhd_bus_inst_table[i].bus == bus) {
			dhd_bus_inst_table[i].type = type;
			dhd_bus_inst_table[i].ops = ops;
			free_slot = i;
			break;
		}
		if (free_slot < 0 && dhd_bus_inst_table[i].bus == NULL)
			free_slot = i;
	}
	if (free_slot >= 0) {
		dhd_bus_inst_table[free_slot].bus = bus;
		dhd_bus_inst_table[free_slot].type = type;
		dhd_bus_inst_table[free_slot].ops = ops;
		dhd_bus_fast_inst = bus;
		dhd_bus_fast_type = type;
		dhd_bus_fast_ops = ops;
	} else {
		DHD_ERROR(("%s: bus instance table full!\n", __func__));
	}
	spin_unlock_irqrestore(&dhd_bus_inst_lock, flags);
}

void
dhd_bus_inst_unregister(struct dhd_bus *bus)
{
	unsigned long flags;
	int i;

	if (!bus)
		return;

	spin_lock_irqsave(&dhd_bus_inst_lock, flags);
	for (i = 0; i < DHD_BUS_MAX_INSTANCES; i++) {
		if (dhd_bus_inst_table[i].bus == bus) {
			dhd_bus_inst_table[i].bus = NULL;
			dhd_bus_inst_table[i].type = DHD_BUS_TYPE_NONE;
			dhd_bus_inst_table[i].ops = NULL;
		}
	}
	if (dhd_bus_fast_inst == bus) {
		dhd_bus_fast_inst = NULL;
		dhd_bus_fast_ops = NULL;
		dhd_bus_fast_type = DHD_BUS_TYPE_NONE;
		for (i = 0; i < DHD_BUS_MAX_INSTANCES; i++) {
			if (dhd_bus_inst_table[i].bus != NULL) {
				dhd_bus_fast_inst = dhd_bus_inst_table[i].bus;
				dhd_bus_fast_type = dhd_bus_inst_table[i].type;
				dhd_bus_fast_ops = dhd_bus_inst_table[i].ops;
				break;
			}
		}
	}
	spin_unlock_irqrestore(&dhd_bus_inst_lock, flags);
}

const struct dhd_bus_ops *
dhd_bus_inst_ops(struct dhd_bus *bus)
{
	unsigned long flags;
	const struct dhd_bus_ops *ops = NULL;
	int i;

	if (!bus)
		return NULL;
	if (likely(bus == dhd_bus_fast_inst))
		return dhd_bus_fast_ops;

	spin_lock_irqsave(&dhd_bus_inst_lock, flags);
	for (i = 0; i < DHD_BUS_MAX_INSTANCES; i++) {
		if (dhd_bus_inst_table[i].bus == bus) {
			ops = dhd_bus_inst_table[i].ops;
			break;
		}
	}
	spin_unlock_irqrestore(&dhd_bus_inst_lock, flags);
	return ops;
}

dhd_bus_type_t
dhd_bus_inst_type(struct dhd_bus *bus)
{
	unsigned long flags;
	dhd_bus_type_t type = DHD_BUS_TYPE_NONE;
	int i;

	if (!bus)
		return DHD_BUS_TYPE_NONE;
	if (likely(bus == dhd_bus_fast_inst))
		return dhd_bus_fast_type;

	spin_lock_irqsave(&dhd_bus_inst_lock, flags);
	for (i = 0; i < DHD_BUS_MAX_INSTANCES; i++) {
		if (dhd_bus_inst_table[i].bus == bus) {
			type = dhd_bus_inst_table[i].type;
			break;
		}
	}
	spin_unlock_irqrestore(&dhd_bus_inst_lock, flags);
	return type;
}

dhd_bus_type_t
dhd_bus_type_from_osl(osl_t *osh)
{
	uint bt;

	if (!osh)
		return DHD_BUS_TYPE_NONE;

	bt = osl_get_bustype(osh);
	switch (bt) {
	case SDIO_BUS:
		return DHD_BUS_TYPE_SDIO;
	case PCI_BUS:
		return DHD_BUS_TYPE_PCIE;
	case USB_BUS:
		return DHD_BUS_TYPE_USB;
	default:
		return DHD_BUS_TYPE_NONE;
	}
}

void
dhd_bus_bind_ops(dhd_pub_t *dhdp, dhd_bus_type_t type)
{
	if (!dhdp)
		return;

	dhdp->bus_type = type;
	switch (type) {
#ifdef BCMSDIO
	case DHD_BUS_TYPE_SDIO:
		dhdp->bus_ops = &sdio_bus_ops;
		dhdp->prot_ops = &cdc_prot_ops;
		break;
#endif
#ifdef BCMPCIE
	case DHD_BUS_TYPE_PCIE:
		dhdp->bus_ops = &pcie_bus_ops;
		dhdp->prot_ops = &msgbuf_prot_ops;
		break;
#endif
#ifdef BCMDBUS
	case DHD_BUS_TYPE_USB:
		dhdp->bus_ops = &usb_bus_ops;
		dhdp->prot_ops = &cdc_prot_ops;
		break;
#endif
	default:
		dhdp->bus_ops = NULL;
		dhdp->prot_ops = NULL;
		DHD_ERROR(("%s: unsupported bus type %d\n", __func__, type));
		break;
	}
}

/* ======================== Bus Lifecycle Registration ======================== */

int
dhd_bus_register(void)
{
	dhd_bus_mode_t mode = dhd_get_bus_mode();
	int err = 0;

	switch (mode) {
#ifdef BCMSDIO
	case DHD_BUS_MODE_SDIO:
		err = sdio_bus_register();
		if (!err)
			dhd_bus_mark_registered(DHD_BUS_TYPE_SDIO, TRUE);
		return err;
#endif
#ifdef BCMPCIE
	case DHD_BUS_MODE_PCIE:
		err = pcie_bus_register();
		if (!err)
			dhd_bus_mark_registered(DHD_BUS_TYPE_PCIE, TRUE);
		return err;
#endif
#ifdef BCMDBUS
	case DHD_BUS_MODE_USB:
		err = usb_bus_register();
		if (!err)
			dhd_bus_mark_registered(DHD_BUS_TYPE_USB, TRUE);
		return err;
#endif
	case DHD_BUS_MODE_AUTO:
	default:
#ifdef BCMSDIO
		if (!dhd_bus_is_registered(DHD_BUS_TYPE_SDIO)) {
			if (sdio_bus_register() == 0)
				dhd_bus_mark_registered(DHD_BUS_TYPE_SDIO, TRUE);
		}
#endif
#ifdef BCMPCIE
		if (!dhd_bus_is_registered(DHD_BUS_TYPE_PCIE)) {
			if (pcie_bus_register() == 0)
				dhd_bus_mark_registered(DHD_BUS_TYPE_PCIE, TRUE);
		}
#endif
#ifdef BCMDBUS
		if (!dhd_bus_is_registered(DHD_BUS_TYPE_USB)) {
			if (usb_bus_register() == 0)
				dhd_bus_mark_registered(DHD_BUS_TYPE_USB, TRUE);
		}
#endif
		return dhd_registered_bus_mask ? 0 : -ENODEV;
	}
}

void
dhd_bus_unregister(void)
{
#ifdef BCMDBUS
	if (dhd_bus_is_registered(DHD_BUS_TYPE_USB)) {
		usb_bus_unregister();
		dhd_bus_mark_registered(DHD_BUS_TYPE_USB, FALSE);
	}
#endif
#ifdef BCMPCIE
	if (dhd_bus_is_registered(DHD_BUS_TYPE_PCIE)) {
		pcie_bus_unregister();
		dhd_bus_mark_registered(DHD_BUS_TYPE_PCIE, FALSE);
	}
#endif
#ifdef BCMSDIO
	if (dhd_bus_is_registered(DHD_BUS_TYPE_SDIO)) {
		sdio_bus_unregister();
		dhd_bus_mark_registered(DHD_BUS_TYPE_SDIO, FALSE);
	}
#endif
}

/* ======================== Bus Operations Dispatchers ======================== */

int
dhd_bus_init(dhd_pub_t *dhdp, bool enforce_mutex)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->init)
		return dhdp->bus_ops->init(dhdp, enforce_mutex);
	return BCME_OK;
}

void
dhd_bus_stop(struct dhd_bus *bus, bool enforce_mutex)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->stop)
		ops->stop(bus, enforce_mutex);
}

int
dhd_bus_devreset(dhd_pub_t *dhdp, uint8 flag)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->devreset)
		return dhdp->bus_ops->devreset(dhdp, flag);
	return BCME_UNSUPPORTED;
}

int
dhd_bus_txdata(struct dhd_bus *bus, void *txp, uint8 ifidx)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->txdata)
		return ops->txdata(bus, txp, ifidx);
	return BCME_ERROR;
}

int
dhd_bus_txdata_commit(struct dhd_bus *bus, void *txp)
{
	return dhd_bus_txdata(bus, txp, 0);
}

int
dhd_bus_txctl(struct dhd_bus *bus, uchar *msg, uint msglen)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->txctl)
		return ops->txctl(bus, msg, msglen);
	return BCME_UNSUPPORTED;
}

int
dhd_bus_rxctl(struct dhd_bus *bus, uchar *msg, uint msglen)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->rxctl)
		return ops->rxctl(bus, msg, msglen);
	return BCME_UNSUPPORTED;
}

int
dhd_bus_iovar_op(dhd_pub_t *dhdp, const char *name,
	void *params, uint plen, void *arg, uint len, bool set)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->iovar_op)
		return dhdp->bus_ops->iovar_op(dhdp, name, params, plen, arg, len, set);
	return BCME_UNSUPPORTED;
}

bool
dhd_bus_watchdog(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->watchdog)
		return dhdp->bus_ops->watchdog(dhdp);
	return FALSE;
}

bool
dhd_bus_dpc(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->dpc)
		return ops->dpc(bus);
	return FALSE;
}

void
dhd_bus_dump(dhd_pub_t *dhdp, struct bcmstrbuf *strbuf)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->dump)
		dhdp->bus_ops->dump(dhdp, strbuf);
}

void
dhd_bus_clearcounts(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->clearcounts)
		dhdp->bus_ops->clearcounts(dhdp);
}

void
dhd_bus_counters(dhd_pub_t *dhdp, struct bcmstrbuf *strbuf)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->counters)
		dhdp->bus_ops->counters(dhdp, strbuf);
}

uint
dhd_bus_chip(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->chip)
		return ops->chip(bus);
	return 0;
}

uint
dhd_bus_chiprev(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->chiprev)
		return ops->chiprev(bus);
	return 0;
}

uint
dhd_bus_chip_id(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->chip_id)
		return dhdp->bus_ops->chip_id(dhdp);
	return 0;
}

uint
dhd_bus_chiprev_id(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->chiprev_id)
		return dhdp->bus_ops->chiprev_id(dhdp);
	return 0;
}

uint
dhd_bus_chippkg_id(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->chippkg_id)
		return dhdp->bus_ops->chippkg_id(dhdp);
	return 0;
}

uint16
dhd_get_chipid(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->get_chipid)
		return ops->get_chipid(bus);
	return (uint16)dhd_bus_chip(bus);
}

void *
dhd_bus_pub(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->pub)
		return ops->pub(bus);
	return NULL;
}

void *
dhd_bus_sih(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->sih)
		return ops->sih(bus);
	return NULL;
}

void *
dhd_bus_txq(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->txq)
		return ops->txq(bus);
	return NULL;
}

uint
dhd_bus_hdrlen(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->hdrlen)
		return ops->hdrlen(bus);
	return 0;
}

int
dhd_bus_get_ids(struct dhd_bus *bus, uint32 *bus_type, uint32 *bus_num, uint32 *slot_num)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->get_ids)
		return ops->get_ids(bus, bus_type, bus_num, slot_num);
	return -1;
}

int
dhd_bus_download_firmware(struct dhd_bus *bus, osl_t *osh,
	char *fw_path, char *nv_path, char *clm_path, char *conf_path)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->download_firmware)
		return ops->download_firmware(bus, osh, fw_path, nv_path, clm_path, conf_path);
	return BCME_UNSUPPORTED;
}

void
dhd_bus_update_fw_nv_path(struct dhd_bus *bus, char *fw_path,
	char *nv_path, char *clm_path, char *conf_path)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->update_fw_nv_path)
		ops->update_fw_nv_path(bus, fw_path, nv_path, clm_path, conf_path);
}

int
dhd_bus_sleep(dhd_pub_t *dhdp, bool sleep, uint32 *intstatus)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->sleep)
		return dhdp->bus_ops->sleep(dhdp, sleep, intstatus);
	return BCME_OK;
}

int
dhd_bus_suspend(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->suspend)
		return dhdp->bus_ops->suspend(dhdp);
	return BCME_OK;
}

int
dhd_bus_resume(dhd_pub_t *dhdp, int stage)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->resume)
		return dhdp->bus_ops->resume(dhdp, stage);
	return BCME_OK;
}

int
dhd_bus_console_in(dhd_pub_t *dhdp, uchar *msg, uint msglen)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->console_in)
		return dhdp->bus_ops->console_in(dhdp, msg, msglen);
	return BCME_UNSUPPORTED;
}

void
dhd_bus_dump_trap_info(struct dhd_bus *bus, struct bcmstrbuf *strbuf)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->dump_trap_info)
		ops->dump_trap_info(bus, strbuf);
}

int
dhd_bus_oob_intr_register(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->oob_intr_register)
		return dhdp->bus_ops->oob_intr_register(dhdp);
	return 0;
}

void
dhd_bus_oob_intr_unregister(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->oob_intr_unregister)
		dhdp->bus_ops->oob_intr_unregister(dhdp);
}

void
dhd_bus_oob_intr_set(dhd_pub_t *dhdp, bool enable)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->oob_intr_set)
		dhdp->bus_ops->oob_intr_set(dhdp, enable);
}

int
dhd_bus_get_oob_irq_num(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->get_oob_irq_num)
		return dhdp->bus_ops->get_oob_irq_num(dhdp);
	return 0;
}

#ifdef DHD_WAKE_STATUS
int
dhd_bus_get_bus_wake(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->get_bus_wake)
		return dhdp->bus_ops->get_bus_wake(dhdp);
	return 0;
}

int
dhd_bus_set_get_bus_wake(dhd_pub_t *dhdp, int set)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->set_get_bus_wake)
		return dhdp->bus_ops->set_get_bus_wake(dhdp, set);
	return 0;
}

wake_counts_t *
dhd_bus_get_wakecount(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->get_wakecount)
		return (wake_counts_t *)dhdp->bus_ops->get_wakecount(dhdp);
	return NULL;
}
#endif /* DHD_WAKE_STATUS */

#ifdef DHD_FW_COREDUMP
int
dhd_bus_mem_dump(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->mem_dump)
		return dhdp->bus_ops->mem_dump(dhdp);
	return BCME_UNSUPPORTED;
}

int
dhd_bus_get_mem_dump(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->get_mem_dump)
		return dhdp->bus_ops->get_mem_dump(dhdp);
	return BCME_UNSUPPORTED;
}
#endif /* DHD_FW_COREDUMP */

int
dhd_bus_readwrite_bp_addr(dhd_pub_t *dhdp, uint addr, uint size, uint *data, bool read)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->readwrite_bp_addr)
		return dhdp->bus_ops->readwrite_bp_addr(dhdp, addr, size, data, read);
	return BCME_UNSUPPORTED;
}

void
dhd_bus_pktq_flush(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->pktq_flush)
		dhdp->bus_ops->pktq_flush(dhdp);
}

bool
dhd_bus_is_multibp_capable(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->is_multibp_capable)
		return ops->is_multibp_capable(bus);
	return FALSE;
}

void
dhd_bus_set_signature_path(struct dhd_bus *bus, char *sig_path)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->set_signature_path)
		ops->set_signature_path(bus, sig_path);
}

struct device *
dhd_bus_to_dev(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->to_dev)
		return ops->to_dev(bus);
	return NULL;
}

int
dhd_get_idletime(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->get_idletime)
		return dhdp->bus_ops->get_idletime(dhdp);
	return 0;
}

int
dhd_socram_dump(struct dhd_bus *bus)
{
	const struct dhd_bus_ops *ops = dhd_bus_inst_ops(bus);
	if (ops && ops->socram_dump)
		return ops->socram_dump(bus);
	return BCME_UNSUPPORTED;
}

bool
dhd_bus_skip_clm(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->bus_ops && dhdp->bus_ops->skip_clm)
		return dhdp->bus_ops->skip_clm(dhdp);
	return FALSE;
}

/* ======================== Protocol Operations Dispatchers ======================== */

int
dhd_prot_attach(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->attach)
		return dhdp->prot_ops->attach(dhdp);
	return BCME_ERROR;
}

void
dhd_prot_detach(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->detach)
		dhdp->prot_ops->detach(dhdp);
}

int
dhd_prot_init(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->init)
		return dhdp->prot_ops->init(dhdp);
	return BCME_OK;
}

void
dhd_prot_stop(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->stop)
		dhdp->prot_ops->stop(dhdp);
}

int
dhd_prot_ioctl(dhd_pub_t *dhdp, int ifidx, wl_ioctl_t *ioc, void *buf, int len)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->ioctl)
		return dhdp->prot_ops->ioctl(dhdp, ifidx, ioc, buf, len);
	return BCME_ERROR;
}

int
dhd_prot_iovar_op(dhd_pub_t *dhdp, const char *name,
	void *params, int plen, void *arg, int len, bool set)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->iovar_op)
		return dhdp->prot_ops->iovar_op(dhdp, name, params, plen, arg, len, set);
	return BCME_UNSUPPORTED;
}

void
dhd_prot_dump(dhd_pub_t *dhdp, struct bcmstrbuf *strbuf)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->dump)
		dhdp->prot_ops->dump(dhdp, strbuf);
}

void
dhd_prot_counters(dhd_pub_t *dhdp, struct bcmstrbuf *strbuf,
	bool print_ringinfo, bool print_pktidinfo)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->counters)
		dhdp->prot_ops->counters(dhdp, strbuf, print_ringinfo, print_pktidinfo);
}

void
dhd_prot_dstats(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->dstats)
		dhdp->prot_ops->dstats(dhdp);
}

void
dhd_prot_hdrpush(dhd_pub_t *dhdp, int ifidx, void *txp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->hdrpush)
		dhdp->prot_ops->hdrpush(dhdp, ifidx, txp);
}

int
dhd_prot_hdrpull(dhd_pub_t *dhdp, int *ifidx, void *rxp, uchar *buf, uint *len)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->hdrpull)
		return dhdp->prot_ops->hdrpull(dhdp, ifidx, rxp, buf, len);
	return 0;
}

uint
dhd_prot_hdrlen(dhd_pub_t *dhdp, void *txp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->hdrlen)
		return dhdp->prot_ops->hdrlen(dhdp, txp);
	return 0;
}

uint16
dhd_prot_get_ioctl_trans_id(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->get_ioctl_trans_id)
		return dhdp->prot_ops->get_ioctl_trans_id(dhdp);
	return (uint16)-1;
}

int
dhd_sync_with_dongle(dhd_pub_t *dhdp)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->sync_with_dongle)
		return dhdp->prot_ops->sync_with_dongle(dhdp);
	return BCME_ERROR;
}

int
dhd_process_pkt_reorder_info(dhd_pub_t *dhdp, uchar *reorder_info_buf,
	uint reorder_info_len, void **pkt, uint32 *pkt_count)
{
	if (dhdp && dhdp->prot_ops && dhdp->prot_ops->process_pkt_reorder_info)
		return dhdp->prot_ops->process_pkt_reorder_info(dhdp,
			reorder_info_buf, reorder_info_len, pkt, pkt_count);
	return 0;
}
