#pragma once
// Developer memory scanner (flag dev.mem_scan, off by default). Used to find
// game values such as the active character's position, the way a cheat-table
// tool would, but inside the mod so nothing is written to disk except log lines.
//
// Drop a file `lhpvr_scan` in the game folder containing one command:
//   ray [maxoff]   new scan: every 3-float group in writable memory that lies in
//                  front of the main camera, within maxoff (default 0.5) of its
//                  centre line, 0.3-15 units ahead
//   moved          keep candidates that changed by more than 0.05 units
//                  (and are still in front of the camera)
//   still          keep candidates that did not change
//   list           log the current candidates
// Results are logged as "mem_scan:" lines (first 40 candidates).
namespace lhpvr::mem_scan {

void OnPresent();  // polls the trigger file; runs the scan on the render thread

}  // namespace lhpvr::mem_scan
