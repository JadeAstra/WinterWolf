// The SSA tier's machine code (emitter plan part S, step S.3): the code laid out with its registers
// (ssa_registers.cpp's Code) written as the encoders' steps, the same steps as the first tier's
// (regions.cpp's make), each named by its stem and the registers it is given.
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "native.h"
#include "ssa.h"
#include "ssa_graph.h"

namespace ww::native::ssa {

std::vector<std::pair<uint32_t, void*>> emit(const Graph& g, const Code& c, std::vector<std::string>* names) {
    const Region& r = *g.region;
    Assembler a;
    a.contextSlot = r.contextSlot;
    a.name = r.name + " (ssa)";
    std::map<int, int> label;  // the code's labels, the assembler's
    for (const Piece& pc : c.pieces) label[pc.label] = a.label();
    auto add = [&](const std::string& n) -> native::Step& {
        if (names != nullptr) names->push_back(n);
        return a.add(n);
    };
    auto regName = [](const std::string& stem, const std::vector<int>& regs) {
        std::string s = stem;
        for (int k : regs) s += "_" + std::to_string(k);
        return s;
    };
    auto fill = [](native::Step& st, const ssa::Step& s) {
        st.ki = s.ki;
        st.kf = s.kf;
        st.slot = s.slot;
        st.slot2 = s.slot2;
        st.ret = s.ret;
        st.proven = s.proven;
    };
    for (const Piece& pc : c.pieces) {
        a.at(label.at(pc.label));
        for (const MOp& m : pc.ops) {
            switch (m.kind) {
                case MOp::Kind::Step: {
                    const ssa::Step& s = *g.nodes[static_cast<size_t>(m.node)].step;
                    // (A move to the register it is in: nothing.)
                    if ((s.stem == "movi" || s.stem == "movf") && m.regs.size() == 2 && m.regs[0] == m.regs[1]) break;
                    native::Step& st = add(regName(s.stem, m.regs));
                    fill(st, s);
                    if (m.jump >= 0) st.jump = label.at(m.jump);
                    if (m.exit >= 0) st.exit = label.at(m.exit);
                    break;
                }
                case MOp::Kind::Move: {
                    if (m.src == m.dst) break;  // (a value become a phi's where it is)
                    const bool fromCell = isCell(m.src), toCell = isCell(m.dst);
                    const int cls = fromCell ? locCls(m.dst) : locCls(m.src);
                    const bool f = cls == Float;
                    if (fromCell && toCell) {
                        // (One cell to another, as a cycle broken through cell 31 may leave: through the
                        // step's own scratch register, none of the region's.)
                        native::Step& st = add("homecopy");
                        st.slot = locIndex(m.dst);
                        st.slot2 = locIndex(m.src);
                    } else if (!fromCell && !toCell) {
                        add(std::string(f ? "movf_" : "movi_") + std::to_string(locIndex(m.dst)) + "_" + std::to_string(locIndex(m.src)));
                    } else if (fromCell) {
                        add(std::string(f ? "homelf_" : "homeli_") + std::to_string(locIndex(m.dst))).slot = locIndex(m.src);
                    } else {
                        add(std::string(f ? "homesf_" : "homesi_") + std::to_string(locIndex(m.src))).slot = locIndex(m.dst);
                    }
                    break;
                }
                case MOp::Kind::SlotLoad: {
                    const Load& l = *g.nodes[static_cast<size_t>(m.node)].load;
                    add(std::string(l.reg.cls == Float ? "loadf_" : "loadi_") + std::to_string(locIndex(m.dst))).slot = l.reg.slot;
                    break;
                }
                case MOp::Kind::Check: {
                    const Load& l = *g.nodes[static_cast<size_t>(m.node)].load;
                    native::Step& st = add(checkOf(g, g.nodes[static_cast<size_t>(m.node)]));
                    st.slot = l.reg.slot;
                    st.exit = label.at(m.exit);
                    break;
                }
                case MOp::Kind::FrameStore: {
                    const ssa::Step& s = g.states[static_cast<size_t>(m.state)].exit->stores[static_cast<size_t>(m.store)];
                    fill(add(regName(s.stem, m.regs)), s);
                    break;
                }
                case MOp::Kind::Jump: add("jump").jump = label.at(m.jump); break;
                case MOp::Kind::Ret: add("ret").ret = m.ret; break;
                case MOp::Kind::Call: {
                    // (Through a table of each class's method, part 7.4: ncallv.)
                    // (A callee with places, 0.9.50277: where they start found first, plcnext, where the context has it not yet.)
                    if (static_cast<const native::CallInfo*>(m.call)->placeCount > 0) add("plcnext");
                    // (One that makes an object and calls its class's initializer on it, 0.9.50277: the object made first, mkblank.)
                    if (const native::CallInfo* const made = static_cast<const native::CallInfo*>(m.call); made->makes != nullptr) {
                        native::Step& blank = add("mkblank");
                        blank.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(made->makes));
                        blank.slot = made->calleeAt;
                        blank.slot2 = made->calleeAt + made->calleeEnd;
                    }
                    native::Step& st = add(static_cast<const native::CallInfo*>(m.call)->table != nullptr ? "ncallv" : "ncall");
                    st.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(m.call));
                    st.jump = label.at(m.jump);
                    if (m.exit >= 0) st.exit = label.at(m.exit);  // (a chain's VM call, past the other classes' checks)
                    break;
                }
                case MOp::Kind::Inline: {  // (emitter plan part 7)
                    native::Step& st = add("inl");
                    st.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(m.call));
                    st.jump = label.at(m.jump);
                    if (m.exit >= 0) st.exit = label.at(m.exit);
                    break;
                }
                case MOp::Kind::Leave: {
                    native::Step& st = add("nleft");
                    st.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(m.call));
                    st.slot2 = m.ret;
                    break;
                }
            }
        }
    }
    void* code = a.finish({});
    if (code == nullptr) return {};
    std::vector<std::pair<uint32_t, void*>> out;
    for (size_t e = 0; e < r.entries.size(); e++)
        if (r.entries[e].way) out.emplace_back(r.entries[e].at, a.address(label.at(c.entryLabels[e])));
    return out;
}

}  // namespace ww::native::ssa
