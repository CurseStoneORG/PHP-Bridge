// EventBridge — the single table that maps a PHP event name to the typed
// C++ event it exports.
//
// Adding an event to the bridge is ONE entry in kEvents below: the PHP
// class name, whether it is cancellable, its field list (which also drives
// the generated cs\event\<Name> class properties) and the fill function
// that copies native fields into the dispatched PHP array. The fill order
// must match the field list order.
#pragma once

#include <main/php.h>

// winnt.h defines VOID as void, which breaks the SDK's DamageCause
// enumerator of the same name on MSVC; plugin code never needs the
// Windows typedef, so the macro is dropped for the whole TU.
#undef VOID

namespace phpbridge {
namespace eventbridge {

// Declares cs\event\<Name> for every entry of the binding table, with the
// typed field properties each exporter fills.
void registerEventClasses(zend_class_entry* eventBase);
// Installs the one native listener per bound event. Idempotent: only the
// first call registers; later requests reuse the inert listeners.
void installListeners();
// Marks/unmarks an event name as having PHP listeners, so events nobody
// listens to skip the export path entirely.
void markListener(const char* phpName);
void clearListeners();

} // namespace eventbridge
} // namespace phpbridge
