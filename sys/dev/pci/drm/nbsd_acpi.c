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
