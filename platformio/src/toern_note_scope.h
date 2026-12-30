#pragma once
// Pointer-only scope: nested timer callbacks restore the interrupted grid.
// A bank switch that replaces the slot while the scope is open must survive
// destruction; restoring the saved pointer would undo that switch.
template<class Grid> struct ToernNoteScope {
  Grid &slot, saved, installed;
  ToernNoteScope(Grid &slot, Grid target):slot(slot),saved(slot),installed(target){slot=target;}
  ~ToernNoteScope(){if(slot==installed)slot=saved;}
};
