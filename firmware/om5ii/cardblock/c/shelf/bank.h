#ifndef CADUCEUS_SHELF_BANK_H
#define CADUCEUS_SHELF_BANK_H

/* An adapter for the already validated OM5F v1 body. The existing OM5F reader
 * owns CRC and range validation. Do not pass raw SD bytes directly. */
struct shelf_record {
    unsigned char recipe[64];
    char name[16];
};

struct shelf_snapshot {
    int valid;
    struct shelf_record record;
};

void shelf_capture(struct shelf_snapshot *slot, const struct shelf_record *record);
int shelf_find(const struct shelf_snapshot *slot, const struct shelf_record *bank, int count);
#endif
