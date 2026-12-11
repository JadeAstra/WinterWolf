// Weak references and cleaners (WeakReference and Cleaner in src/std/weak.ww; Lykos's WeakRef and
// FinalizationRegistry are made on them): what the collector does not count as keeping a value
// alive. Both are tables of the VM's own, looked at once marking is over (VM::sweepWeak, from
// collectGarbage): a WeakReference whose value nothing else reached is cleared; a Cleaner's job
// whose target nothing else reached is posted to the event loop. A WeakReference's entry goes
// with the WeakReference itself, a handle the collector frees as any other value.
#include "builtins.h"
#include "vm.h"

namespace ww {

namespace {

ObjClass* weakHolder(VM& vm, const char* name) {
    ObjClass* made = vm.alloc<ObjClass>(vm.intern(name));
    vm.defineGlobal(std::string("__") + name, Value::object(made));
    return made;
}

void define(VM& vm, ObjClass* on, const char* name, int minArgs, int maxArgs, NativeFn fn) {
    on->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(on->name->utf8() + "." + name, minArgs, maxArgs, fn)));
}

// The id a WeakReference's handle carries.
int64_t handleId(VM& vm, Value handle) {
    if (!handle.isObj() || handle.as.obj->type != ObjType::Resource) throw vm.runtimeError(Thrown::IllegalArgumentException, "not a weak reference");
    return static_cast<ObjResource*>(handle.as.obj)->id;
}

bool reached(const Obj* obj) { return obj->marked || obj->immortal; }

}  // namespace

// Marking is over: what nothing else reached is let go of here, before the sweep frees it.
void VM::sweepWeak() {
    for (auto it = weakRefs_.begin(); it != weakRefs_.end();) {
        if (!reached(it->second.handle)) {
            it = weakRefs_.erase(it);  // the WeakReference itself goes
            continue;
        }
        if (it->second.target.isObj() && !reached(it->second.target.as.obj)) it->second.target = Value::null();
        ++it;
    }
    for (auto& [id, cleanup] : cleanups_) {
        if (cleanup.due || reached(cleanup.target.as.obj)) continue;
        // Its job, marked with the roots, runs on the loop; it stays listed until then, so that a
        // cancel() before it runs still calls it off, as JavaScript's unregister does.
        cleanup.due = true;
        cleanup.target = Value::null();
        postNative([id = id](VM& vm) { vm.runCleanup(id); });
    }
}

// A collected target's job, under the host it was registered under, unless called off since.
void VM::runCleanup(int64_t id) {
    auto found = cleanups_.find(id);
    if (found == cleanups_.end()) return;
    TempRoot job(*this, found->second.job);
    std::shared_ptr<Host> host = std::move(found->second.host);
    cleanups_.erase(found);
    HostScope in(*this, std::move(host));
    call(job.get(), 0, nullptr);
}

void registerWeak(VM& vm) {
    ObjClass* weak = weakHolder(vm, "weak");

    // A handle for a weak reference to `target`; a value that is not an object (an int, say) is
    // never collected, and is simply kept.
    define(vm, weak, "ref", 1, 1, [](VM& vm, int, Value* args) -> Value {
        const int64_t id = vm.nextWeakId_++;
        ObjResource* handle = vm.alloc<ObjResource>("WeakReference", id, nullptr);
        vm.weakRefs_[id] = VM::WeakEntry{handle, args[0]};
        return Value::object(handle);
    });
    // The value, or null once collected or cleared.
    define(vm, weak, "get", 1, 1, [](VM& vm, int, Value* args) -> Value {
        auto found = vm.weakRefs_.find(handleId(vm, args[0]));
        return found == vm.weakRefs_.end() ? Value::null() : found->second.target;
    });
    define(vm, weak, "clear", 1, 1, [](VM& vm, int, Value* args) -> Value {
        auto found = vm.weakRefs_.find(handleId(vm, args[0]));
        if (found != vm.weakRefs_.end()) found->second.target = Value::null();
        return Value::null();
    });
    // `job` (a function of no arguments, kept alive) to post to the event loop once `target`
    // is collected: the registration's id.
    define(vm, weak, "register", 2, 2, [](VM& vm, int, Value* args) -> Value {
        if (!args[0].isObj() || args[0].as.obj->immortal) {
            throw vm.runtimeError(Thrown::IllegalArgumentException, "a Cleaner watches an object the collector can free, not " + vm.typeName(args[0]));
        }
        const int64_t id = vm.nextWeakId_++;
        vm.cleanups_[id] = VM::CleanupEntry{args[0], args[1], vm.currentHostShared()};
        return Value::integer(id);
    });
    // The registration called off: true where it was still waiting.
    define(vm, weak, "unregister", 1, 1, [](VM& vm, int, Value* args) -> Value {
        return Value::boolean(vm.cleanups_.erase(vm.toInt(args[0], "registration")) > 0);
    });
    // How many registrations are waiting (for tests).
    define(vm, weak, "waiting", 0, 0, [](VM& vm, int, Value*) -> Value { return Value::integer(static_cast<int64_t>(vm.cleanups_.size())); });
}

}  // namespace ww
