/*
 * ios-j2prime: IOHIDEventService minimal (diadaptasi dari proyek `sweet`).
 * IOHIDEventServiceUserClient, IOHIDEventServiceQueue dan IOHIDEvent dipakai apa adanya dari
 * IOHIDFamily-1090.270.6 (iOS 12); kelas ini hanya menyediakan antarmuka yang mereka pakai.
 */
#ifndef _IOKIT_HID_IOHIDEVENTSERVICE_H
#define _IOKIT_HID_IOHIDEVENTSERVICE_H

#include <IOKit/IOService.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOCommandGate.h>
#include "IOHIDEventTypes.h"

class IOHIDEvent;

/* dispatchEvent options (IOHIDFamily IOHIDEventService.h) */
enum {
	kHIDDispatchOptionDeliveryNotificationForce         = (1 << 12),
	kHIDDispatchOptionDeliveryNotificationSuppress      = (1 << 13)
};

class IOHIDEventService : public IOService
{
	OSDeclareDefaultStructors(IOHIDEventService);

public:
	typedef void (*Action)(OSObject *target, OSObject *sender, void *context, OSObject *event, IOOptionBits options);

	virtual bool            start(IOService *provider) override;
	virtual void            free(void) override;

	virtual bool            open(IOService *client, IOOptionBits options, void *context, Action action);
	virtual void            close(IOService *forClient, IOOptionBits options = 0) override;

	virtual IOHIDEvent *    copyEvent(IOHIDEventType type, IOHIDEvent *matching = 0, IOOptionBits options = 0);
	virtual IOHIDEvent *    copyMatchingEvent(OSDictionary *matching);
	virtual IOReturn        setElementValue(UInt32 usagePage, UInt32 usage, UInt32 value);
	virtual IOReturn        setProperties(OSObject *properties) override;

	virtual UInt32          getPrimaryUsagePage();
	virtual UInt32          getPrimaryUsage();

	virtual IOReturn        newUserClient(task_t owningTask, void *securityID, UInt32 type,
	    OSDictionary *properties, IOUserClient **handler) override;

protected:
	virtual bool            handleOpen(IOService *client, IOOptionBits options, void *argument) override;
	virtual void            handleClose(IOService *client, IOOptionBits options) override;
	virtual bool            handleIsOpen(const IOService *client) const override;

	bool                    handleIsOpenLocked(const IOService *client) const;
	virtual void            dispatchEvent(IOHIDEvent *event, IOOptionBits options = 0);

	/* Published as HID properties by start(). */
	virtual OSString *      getTransport();
	virtual OSString *      getProduct();
	virtual UInt32          getVendorID();
	virtual UInt32          getProductID();
	virtual UInt32          getReportInterval();

	IOWorkLoop *            _hidWorkLoop;
	IOCommandGate *         _hidGate;
	IOLock *                _clientLock;
	OSArray *               _clients;	/* IOHIDEventServiceClient per open client */
};

#endif /* _IOKIT_HID_IOHIDEVENTSERVICE_H */
