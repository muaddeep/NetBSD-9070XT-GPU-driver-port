/*
 * ACPI tables for the DRM port.  This is a file of its own because ACPICA's
 * names clash with those of the Linux compat headers.
 */
#include <sys/param.h>
#include <sys/systm.h>

#include <dev/acpi/acpivar.h>

const void *nbsd_acpi_table(const char *, size_t *);

/* Tables that the firmware passed stay mapped, so there is no release. */
const void *
nbsd_acpi_table(const char *sig, size_t *lenp)
{
	ACPI_TABLE_HEADER *hdr;
	char name[ACPI_NAMESEG_SIZE + 1];

	if (acpi_softc == NULL)
		return NULL;
	strlcpy(name, sig, sizeof(name));
	if (ACPI_FAILURE(AcpiGetTable(name, 1, &hdr)))
		return NULL;
	*lenp = hdr->Length;
	return hdr;
}

/*
 * Ask the graphics firmware (ATIF function 16) how the brightness of the
 * built-in panel follows the backlight signal.  The answer is a struct
 * atif_qbtc_output; returns its length, or 0 if there is none.
 */
size_t nbsd_acpi_backlight_curve(uint8_t *, size_t);

size_t
nbsd_acpi_backlight_curve(uint8_t *out, size_t outlen)
{
	uint8_t req[4] = { sizeof(req), 0, 0 /* first LCD */, 0 };
	struct acpi_devnode *ad;
	ACPI_OBJECT arg[2], *obj;
	ACPI_OBJECT_LIST args = { .Count = 2, .Pointer = arg };
	ACPI_BUFFER ret;
	ACPI_HANDLE h;
	size_t len = 0;

	if (acpi_softc == NULL)
		return 0;
	arg[0].Type = ACPI_TYPE_INTEGER;
	arg[0].Integer.Value = 16;
	arg[1].Type = ACPI_TYPE_BUFFER;
	arg[1].Buffer.Length = sizeof(req);
	arg[1].Buffer.Pointer = req;

	SIMPLEQ_FOREACH(ad, &acpi_softc->sc_head, ad_list) {
		if (ad->ad_handle == NULL ||
		    ACPI_FAILURE(AcpiGetHandle(ad->ad_handle, "ATIF", &h)))
			continue;
		ret.Pointer = NULL;
		ret.Length = ACPI_ALLOCATE_BUFFER;
		if (ACPI_FAILURE(AcpiEvaluateObject(h, NULL, &args, &ret)))
			continue;
		obj = ret.Pointer;
		if (obj != NULL && obj->Type == ACPI_TYPE_BUFFER &&
		    obj->Buffer.Length >= 10) {
			len = obj->Buffer.Pointer[0] |
			    obj->Buffer.Pointer[1] << 8;
			len = MIN(MIN(len, obj->Buffer.Length), outlen);
			memcpy(out, obj->Buffer.Pointer, len);
			/* A size, an error code of 0 and sane limits. */
			if (len < 10 || out[4] != 0 || out[7] >= out[8] ||
			    len < 10 + 2 * (size_t)out[9])
				len = 0;
		}
		if (ret.Pointer != NULL)
			ACPI_FREE(ret.Pointer);
		if (len != 0)
			break;
	}
	return len;
}
