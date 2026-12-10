#include "bank.h"

void shelf_capture(struct shelf_snapshot *slot, const struct shelf_record *record)
{
    for (int i = 0; i < 64; i++)
        slot->record.recipe[i] = record->recipe[i];
    for (int i = 0; i < 16; i++)
        slot->record.name[i] = record->name[i];
    slot->valid = 1;
}

static int same_record(const struct shelf_record *a, const struct shelf_record *b)
{
    for (int i = 0; i < 64; i++)
        if (a->recipe[i] != b->recipe[i])
            return 0;
    for (int i = 0; i < 16; i++)
        if (a->name[i] != b->name[i])
            return 0;
    return 1;
}

int shelf_find(const struct shelf_snapshot *slot, const struct shelf_record *bank, int count)
{
    int match = -1;
    if (!slot->valid || count < 1 || count > 10)
        return -1;
    for (int i = 0; i < count; i++) {
        if (same_record(&slot->record, &bank[i])) {
            if (match >= 0)
                return -1;
            match = i;
        }
    }
    return match;
}
