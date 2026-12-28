// PRE and POST module for omkit/emu/run_nnt.py: pm_timer.mjs's start of OMKit, and job 13's stock program put where core reads
// it from the flash on a camera (OM-Emu models no NAND but the file system's). SAFE_FILE: its 0x600 bytes.
import { readFileSync } from 'node:fs';
import timer from './pm_timer.mjs';
export default async function (g) {
  if (!g.__nntSafe) { g.__nntSafe = 1; g.__M.dbgWrite(0xa377fa00, readFileSync(process.env.SAFE_FILE)); }
  return timer(g);
}
