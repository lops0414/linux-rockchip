/*
 * Unified runtime bus & protocol operations abstraction for 3-in-1 bcmdhd
 * (SDIO / PCIe / USB single-module runtime dispatch).
 *
 * SPDX-License-Identifier: GPL-2.0
 */

#ifndef _dhd_bus_ops_h_
#define _dhd_bus_ops_h_

#include <typedefs.h>
#include <osl.h>
#include <bcmutils.h>
#include <wlioctl.h>

struct dhd_pub;
struct dhd_bus;
struct device;
struct bcmstrbuf;

/* Runtime bus backend identity */
typedef enum dhd_bus_type {
	DHD_BUS_TYPE_NONE = 0,
	DHD_BUS_TYPE_SDIO,
	DHD_BUS_TYPE_PCIE,
	DHD_BUS_TYPE_USB,
} dhd_bus_type_t;

/* Module parameter bus_mode selection */
typedef enum dhd_bus_mode {
	DHD_BUS_MODE_AUTO = 0,
	DHD_BUS_MODE_SDIO,
	DHD_BUS_MODE_PCIE,
	DHD_BUS_MODE_USB,
} dhd_bus_mode_t;

/* Bus-layer runtime dispatch table (implemented by SDIO, PCIe, USB backends) */
struct dhd_bus_ops {
	const char *name;
	dhd_bus_type_t type;

	int (*init)(struct dhd_pub *dhdp, bool enforce_mutex);
	void (*stop)(struct dhd_bus *bus, bool enforce_mutex);
	int (*devreset)(struct dhd_pub *dhdp, uint8 flag);

	int (*txdata)(struct dhd_bus *bus, void *txp, uint8 ifidx);
	int (*txctl)(struct dhd_bus *bus, uchar *msg, uint msglen);
	int (*rxctl)(struct dhd_bus *bus, uchar *msg, uint msglen);

	int (*iovar_op)(struct dhd_pub *dhdp, const char *name,
		void *params, uint plen, void *arg, uint len, bool set);
	bool (*watchdog)(struct dhd_pub *dhdp);
	bool (*dpc)(struct dhd_bus *bus);

	void (*dump)(struct dhd_pub *dhdp, struct bcmstrbuf *strbuf);
	void (*clearcounts)(struct dhd_pub *dhdp);
	void (*counters)(struct dhd_pub *dhdp, struct bcmstrbuf *strbuf);

	uint (*chip)(struct dhd_bus *bus);
	uint (*chiprev)(struct dhd_bus *bus);
	uint (*chip_id)(struct dhd_pub *dhdp);
	uint (*chiprev_id)(struct dhd_pub *dhdp);
	uint (*chippkg_id)(struct dhd_pub *dhdp);
	uint16 (*get_chipid)(struct dhd_bus *bus);

	void *(*pub)(struct dhd_bus *bus);
	void *(*sih)(struct dhd_bus *bus);
	void *(*txq)(struct dhd_bus *bus);
	uint (*hdrlen)(struct dhd_bus *bus);
	int (*get_ids)(struct dhd_bus *bus, uint32 *bus_type,
		uint32 *bus_num, uint32 *slot_num);

	int (*download_firmware)(struct dhd_bus *bus, osl_t *osh,
		char *fw_path, char *nv_path, char *clm_path, char *conf_path);
	void (*update_fw_nv_path)(struct dhd_bus *bus, char *fw_path,
		char *nv_path, char *clm_path, char *conf_path);

	int (*sleep)(struct dhd_pub *dhdp, bool sleep, uint32 *intstatus);
	int (*suspend)(struct dhd_pub *dhdp);
	int (*resume)(struct dhd_pub *dhdp, int stage);

	int (*console_in)(struct dhd_pub *dhdp, uchar *msg, uint msglen);
	void (*dump_trap_info)(struct dhd_bus *bus, struct bcmstrbuf *strbuf);

	int (*oob_intr_register)(struct dhd_pub *dhdp);
	void (*oob_intr_unregister)(struct dhd_pub *dhdp);
	void (*oob_intr_set)(struct dhd_pub *dhdp, bool enable);
	int (*get_oob_irq_num)(struct dhd_pub *dhdp);

#ifdef DHD_WAKE_STATUS
	int (*get_bus_wake)(struct dhd_pub *dhdp);
	int (*set_get_bus_wake)(struct dhd_pub *dhdp, int set);
	void *(*get_wakecount)(struct dhd_pub *dhdp);
#endif

#ifdef DHD_FW_COREDUMP
	int (*mem_dump)(struct dhd_pub *dhdp);
	int (*get_mem_dump)(struct dhd_pub *dhdp);
#endif

	int (*readwrite_bp_addr)(struct dhd_pub *dhdp, uint addr, uint size,
		uint *data, bool read);
	void (*pktq_flush)(struct dhd_pub *dhdp);
	bool (*is_multibp_capable)(struct dhd_bus *bus);
	void (*set_signature_path)(struct dhd_bus *bus, char *sig_path);

	struct device *(*to_dev)(struct dhd_bus *bus);
	int (*get_idletime)(struct dhd_pub *dhdp);
	int (*socram_dump)(struct dhd_bus *bus);
	bool (*skip_clm)(struct dhd_pub *dhdp);
};

/* Protocol-layer runtime dispatch table (implemented by CDC/BDC and MsgBuf) */
struct dhd_prot_ops {
	const char *name;

	int (*attach)(struct dhd_pub *dhdp);
	void (*detach)(struct dhd_pub *dhdp);
	int (*init)(struct dhd_pub *dhdp);
	void (*stop)(struct dhd_pub *dhdp);

	int (*ioctl)(struct dhd_pub *dhdp, int ifidx, wl_ioctl_t *ioc,
		void *buf, int len);
	int (*iovar_op)(struct dhd_pub *dhdp, const char *name,
		void *params, int plen, void *arg, int len, bool set);

	void (*dump)(struct dhd_pub *dhdp, struct bcmstrbuf *strbuf);
	void (*counters)(struct dhd_pub *dhdp, struct bcmstrbuf *strbuf,
		bool print_ringinfo, bool print_pktidinfo);
	void (*dstats)(struct dhd_pub *dhdp);

	void (*hdrpush)(struct dhd_pub *dhdp, int ifidx, void *txp);
	int (*hdrpull)(struct dhd_pub *dhdp, int *ifidx, void *rxp,
		uchar *buf, uint *len);
	uint (*hdrlen)(struct dhd_pub *dhdp, void *txp);
	uint16 (*get_ioctl_trans_id)(struct dhd_pub *dhdp);

	int (*sync_with_dongle)(struct dhd_pub *dhdp);
	int (*process_pkt_reorder_info)(struct dhd_pub *dhdp,
		uchar *reorder_info_buf, uint reorder_info_len,
		void **pkt, uint32 *pkt_count);
};

/* Backend ops tables */
#ifdef BCMSDIO
extern const struct dhd_bus_ops sdio_bus_ops;
extern int sdio_bus_register(void);
extern void sdio_bus_unregister(void);
#endif

#ifdef BCMPCIE
extern const struct dhd_bus_ops pcie_bus_ops;
extern int pcie_bus_register(void);
extern void pcie_bus_unregister(void);
#endif

#ifdef BCMDBUS
extern const struct dhd_bus_ops usb_bus_ops;
extern int usb_bus_register(void);
extern void usb_bus_unregister(void);
#endif

#if defined(BCMSDIO) || defined(BCMDBUS)
extern const struct dhd_prot_ops cdc_prot_ops;
#endif

#ifdef BCMPCIE
extern const struct dhd_prot_ops msgbuf_prot_ops;
#endif

/* Instance-to-ops registry & lifecycle binding */
extern void dhd_bus_inst_register(struct dhd_bus *bus, dhd_bus_type_t type,
	const struct dhd_bus_ops *ops);
extern void dhd_bus_inst_unregister(struct dhd_bus *bus);
extern const struct dhd_bus_ops *dhd_bus_inst_ops(struct dhd_bus *bus);
extern dhd_bus_type_t dhd_bus_inst_type(struct dhd_bus *bus);
extern dhd_bus_type_t dhd_bus_type_from_osl(osl_t *osh);
extern void dhd_bus_bind_ops(struct dhd_pub *dhdp, dhd_bus_type_t type);

/* Runtime bus_mode & registration tracking */
extern dhd_bus_mode_t dhd_get_bus_mode(void);
extern const char *dhd_bus_type_str(dhd_bus_type_t type);
extern void dhd_bus_mark_registered(dhd_bus_type_t type, bool registered);
extern bool dhd_bus_is_registered(dhd_bus_type_t type);

/* 2-argument commit callback wrapper for dhd_wlfc_commit_packets */
extern int dhd_bus_txdata_commit(struct dhd_bus *bus, void *txp);

/* Runtime bus type helper predicates */
#define DHD_IS_SDIO(dhdp)	((dhdp) != NULL && (dhdp)->bus_type == DHD_BUS_TYPE_SDIO)
#define DHD_IS_PCIE(dhdp)	((dhdp) != NULL && (dhdp)->bus_type == DHD_BUS_TYPE_PCIE)
#define DHD_IS_USB(dhdp)	((dhdp) != NULL && (dhdp)->bus_type == DHD_BUS_TYPE_USB)
#define DHD_IS_CDC(dhdp)	(DHD_IS_SDIO(dhdp) || DHD_IS_USB(dhdp))
#define DHD_IS_MSGBUF(dhdp)	DHD_IS_PCIE(dhdp)

#endif /* _dhd_bus_ops_h_ */
