/* The USB side of the pen tablets: a logical device driver for libusbd (cellUsbd), which calls probe, attach and detach
 * and the transfers' callbacks on a thread of its own. */
#include <stdlib.h>
#include <string.h>
#include <sys/mutex.h>
#include <ppu-asm.h>
#include <sysmodule/sysmodule.h>
#include <usb/usb.h>

#include "libinput_tablet.h"

#define RDESC_MAX       1024
#define INTR_MAX        64
#define QUEUE           128 /* a power of two */

#define HID_SET_REPORT  0x09
#define REPORT_FEATURE  0x03
#define DESC_HID_REPORT 0x22
#define TO_HOST_IFACE   0x81
#define CLASS_OUT_IFACE 0x21

static struct {
    bool on, module, lib;
    s32 dev, ctrl, intr; /* the tablet in use; dev -1: none */
    bool streaming;
    u8 iface, ep;
    u16 packet, rdesc_len;
    u8 *ctl, *in; /* memory the USB hardware can reach */
    usbEndpointDescriptor *epd;
    usbDeviceRequest req;
    tb_info info;
    hidp_desc desc;
    hidp_pen pen;
    tb_sample state, queue[QUEUE];
    u32 head, tail;
    int errors;
} T;
static sys_mutex_t mtx;

static void lock(void)
{
    if (mtx) sysMutexLock(mtx, 0);
}
static void unlock(void)
{
    if (mtx) sysMutexUnlock(mtx);
}

/* descriptors are as they came over the bus: little-endian */
static u16 le16p(const void *p)
{
    const u8 *b = p;
    return (u16)(b[0] | b[1] << 8);
}

static bool is_udraw(u16 vid, u16 pid)
{
    return vid == UDRAW_VID && pid == UDRAW_PID;
}
static bool tablet_vendor(u16 vid)
{
    return vid == 0x056A || vid == 0x256C || vid == 0x28BD || vid == 0x2FEB || vid == 0x5543 || vid == 0x172F;
}

static bool ids_of(s32 dev, u16 *vid, u16 *pid)
{
    const u8 *d = usbScanStaticDescriptor(dev, NULL, USB_DESCRIPTOR_TYPE_DEVICE);
    if (!d) return false;
    *vid = le16p(d + 8);
    *pid = le16p(d + 10);
    return true;
}

/* The n-th HID interface with an interrupt IN endpoint. */
static bool find_iface(s32 dev, int n)
{
    u8 *i = NULL;
    while ((i = usbScanStaticDescriptor(dev, i, USB_DESCRIPTOR_TYPE_INTERFACE))) {
        if (i[5] != USB_CLASS_HID || i[3] != 0) continue;
        u8 *next = usbScanStaticDescriptor(dev, i, USB_DESCRIPTOR_TYPE_INTERFACE);
        u8 *hid = usbScanStaticDescriptor(dev, i, USB_DESCRIPTOR_TYPE_HID);
        u8 *e = i;
        while ((e = usbScanStaticDescriptor(dev, e, USB_DESCRIPTOR_TYPE_ENDPOINT)) && (!next || e < next))
            if ((e[2] & 0x80) && (e[3] & 3) == USB_ENDPOINT_TRANSFER_TYPE_INTERRUPT) break;
        if (!e || (next && e > next) || n-- > 0) continue;
        T.iface = i[2];
        T.epd = (usbEndpointDescriptor *)e;
        T.packet = le16p(e + 4) & 0x7FF;
        T.rdesc_len = hid && (!next || hid < next) ? le16p(hid + 7) : 0;
        return true;
    }
    return false;
}

/* ---- the steps after a tablet is plugged in, each from the callback of the one before */

static void read_more(void);

static void on_report(s32 result, s32 count, void *arg)
{
    (void)arg;
    if (T.dev < 0) return;
    if (result != 0) {
        if (++T.errors < 20) read_more();
        return;
    }
    T.errors = 0;
    lock();
    tb_sample s = T.state;
    if (count > 0 && (T.info.udraw ? inpw_udraw_report(T.in, (u32)count, &s)
                                   : inpw_pen_report(&T.desc, &T.pen, T.in, (u32)count, &s))) {
        if (!s.in_range) s.x = T.state.x, s.y = T.state.y; /* where it was last seen */
        inpw_tablet_finish(&T.info, &s);
        T.state = s;
        u32 next = (T.head + 1) & (QUEUE - 1);
        if (next == T.tail) T.tail = (T.tail + 1) & (QUEUE - 1); /* drop the oldest */
        T.queue[T.head] = s;
        T.head = next;
    }
    unlock();
    read_more();
}

static void read_more(void)
{
    usbInterruptTransfer(T.intr, T.in, T.packet < INTR_MAX ? T.packet : INTR_MAX, on_report, NULL);
}

static void stream(void)
{
    T.intr = usbOpenPipe(T.dev, T.epd);
    if (T.intr < 0) return;
    T.streaming = true;
    read_more();
}

static void on_mode(s32 result, s32 count, void *arg)
{
    (void)result, (void)count, (void)arg;
    if (T.dev >= 0) stream();
}

static bool ask_report_descriptor(void);
static int iface_no;

static void on_descriptor(s32 result, s32 count, void *arg)
{
    (void)arg;
    if (T.dev < 0) return;
    if (result != 0 || count <= 0 || !hidp_parse(T.ctl, (u32)count, &T.desc) || !hidp_find_pen(&T.desc, &T.pen)) {
        /* a mouse or keyboard interface of the tablet: try its next one */
        if (find_iface(T.dev, ++iface_no)) ask_report_descriptor();
        return;
    }
    inpw_pen_info(&T.pen, &T.info);
    const hidp_field *f = T.pen.input_mode; /* pens that start out as a mouse */
    u32 len = f ? hidp_report_bytes(&T.desc, HIDP_FEATURE, f->report_id) : 0, skip = T.desc.uses_ids ? 1 : 0;
    if (!f || !len || len > INTR_MAX) {
        stream();
        return;
    }
    memset(T.ctl, 0, len);
    T.ctl[0] = f->report_id;
    hidp_put(f, T.ctl + skip, len - skip, 2);
    T.req.bmRequestType = CLASS_OUT_IFACE;
    T.req.bRequest = HID_SET_REPORT;
    T.req.wValue = (u16)(REPORT_FEATURE << 8 | f->report_id);
    T.req.wIndex = T.iface;
    T.req.wLength = (u16)len;
    if (usbControlTransfer(T.ctrl, &T.req, T.ctl, on_mode, NULL) != 0) stream();
}

static bool ask_report_descriptor(void)
{
    u16 len = T.rdesc_len && T.rdesc_len <= RDESC_MAX ? T.rdesc_len : RDESC_MAX;
    T.req.bmRequestType = TO_HOST_IFACE;
    T.req.bRequest = USB_REQUEST_GET_DESCRIPTOR;
    T.req.wValue = DESC_HID_REPORT << 8;
    T.req.wIndex = T.iface;
    T.req.wLength = len;
    return usbControlTransfer(T.ctrl, &T.req, T.ctl, on_descriptor, NULL) == 0;
}

static void on_configured(s32 result, s32 count, void *arg)
{
    (void)count, (void)arg;
    if (T.dev < 0 || result != 0) return;
    if (T.info.udraw)
        stream();
    else
        ask_report_descriptor();
}

/* ---- the driver */

static s32 probe(s32 dev)
{
    u16 vid, pid;
    if (T.dev >= 0 || !ids_of(dev, &vid, &pid) || !(is_udraw(vid, pid) || tablet_vendor(vid))) return -1;
    return find_iface(dev, 0) ? 0 : -1;
}

static s32 attach(s32 dev)
{
    u16 vid, pid;
    const u8 *cfg = usbScanStaticDescriptor(dev, NULL, USB_DESCRIPTOR_TYPE_CONFIG);
    iface_no = 0;
    if (T.dev >= 0 || !cfg || !ids_of(dev, &vid, &pid) || !find_iface(dev, 0)) return -1;
    memset(&T.info, 0, sizeof(T.info));
    memset(&T.state, 0, sizeof(T.state));
    T.info.vid = vid;
    T.info.pid = pid;
    if (is_udraw(vid, pid)) {
        T.info.udraw = true;
        T.info.max_x = 1919;
        T.info.max_y = 1079;
        T.info.max_pressure = UDRAW_PRESS_MAX;
    }
    T.ctrl = usbOpenPipe(dev, NULL);
    if (T.ctrl < 0) return -1;
    T.errors = 0;
    T.dev = dev;
    T.req.bmRequestType = 0;
    T.req.bRequest = USB_REQUEST_SET_CONFIGURATION;
    T.req.wValue = cfg[5];
    T.req.wIndex = 0;
    T.req.wLength = 0;
    if (usbControlTransfer(T.ctrl, &T.req, NULL, on_configured, NULL) == 0) return 0;
    T.dev = -1;
    return -1;
}

static s32 detach(s32 dev)
{
    if (dev != T.dev) return -1;
    T.dev = -1; /* the pipes go with the device */
    T.streaming = false;
    lock();
    T.state.in_range = false;
    T.state.buttons = 0;
    unlock();
    return 0;
}

/* The driver's table as the system's library reads it, with 32-bit pointers. PSL1GHT's usbRegisterLdd() makes that copy
 * on its stack, but the library may look at the table again while the driver is registered: this one stays. */
static u32 ops[4] __attribute__((aligned(16)));
s32 usbRegisterLddEx(void *);
s32 usbUnregisterLddEx(void *);
s32 usbRegisterExtraLddEx(void *, u16 vendor_id, u16 product_id);
s32 usbUnregisterExtraLddEx(void *);

static void fill_ops(void)
{
    ops[0] = (u32)__get_addr32("ps3_tablet");
    ops[1] = (u32)__get_opd32(probe);
    ops[2] = (u32)__get_opd32(attach);
    ops[3] = (u32)__get_opd32(detach);
}

int32_t TB_Init(void)
{
    if (T.on) return 0;
    if (!mtx) {
        sys_mutex_attr_t a;
        sysMutexAttrInitialize(a);
        a.attr_recursive = SYS_MUTEX_ATTR_RECURSIVE;
        s32 r = sysMutexCreate(&mtx, &a);
        if (r != 0) return r;
    }
    T.dev = -1;
    T.head = T.tail = 0;
    T.streaming = false;
    T.module = sysModuleLoad(SYSMODULE_USB) == 0;
    s32 r = usbInit();
    T.lib = r == 0;
    T.on = true;
    if (r == 0 && !T.ctl) r = usbAllocateMemory((void **)&T.ctl, RDESC_MAX);
    if (r == 0 && !T.in) r = usbAllocateMemory((void **)&T.in, INTR_MAX);
    /* the system's controller driver has the uDraw otherwise: a driver for its own IDs goes before that */
    fill_ops();
    if (r == 0) usbRegisterExtraLddEx(ops, UDRAW_VID, UDRAW_PID);
    if (r == 0) r = usbRegisterLddEx(ops);
    if (r != 0) TB_Shutdown();
    return r;
}

void TB_Shutdown(void)
{
    if (!T.on) return;
    T.on = false;
    if (T.lib) {
        usbUnregisterExtraLddEx(ops);
        usbUnregisterLddEx(ops);
        T.dev = -1;
        if (T.ctl) usbFreeMemory(T.ctl);
        if (T.in) usbFreeMemory(T.in);
        usbEnd();
    }
    T.ctl = T.in = NULL;
    T.lib = T.streaming = false;
    if (T.module) sysModuleUnload(SYSMODULE_USB);
    T.module = false;
}

bool TB_Connected(void)
{
    return T.on && T.streaming;
}

bool TB_GetInfo(tb_info *info)
{
    if (!TB_Connected()) return false;
    *info = T.info;
    return true;
}

void TB_GetState(tb_sample *out)
{
    lock();
    *out = T.state;
    unlock();
}

bool TB_Pop(tb_sample *out)
{
    if (!T.on) return false;
    lock();
    bool got = T.head != T.tail;
    if (got) {
        *out = T.queue[T.tail];
        T.tail = (T.tail + 1) & (QUEUE - 1);
    }
    unlock();
    return got;
}

void TB_ToScreen(const tb_sample *s, int w, int h, int *x, int *y)
{
    inpw_tablet_fit(&T.info, s, w, h, x, y);
}
