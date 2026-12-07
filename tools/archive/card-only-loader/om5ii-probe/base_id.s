/* The probe base's id: 'BORP', not a hash. It differs from every real base id, so the probe base refuses
 * ordinary card files and the ordinary base refuses the probe's (tools/mkcardblock.py PROBE_BASE_ID). */
.global BASE_ID
.set BASE_ID, 0x50524f42
