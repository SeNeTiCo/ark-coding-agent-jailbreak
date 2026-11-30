#include "execution/unicorn_runner.hpp"
#include <unicorn/unicorn.h>
#include <unicorn/x86.h>
#include <QElapsedTimer>
#include <QJsonArray>
#include <map>
#include <memory>
#include <stdexcept>

namespace {
QString hex(quint64 n) { return "0x" + QString::number(n, 16); }
void checked(uc_err error) { if (error != UC_ERR_OK) throw std::runtime_error(uc_strerror(error)); }
const int ids[] = {UC_X86_REG_RAX,UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_RBX,UC_X86_REG_RSP,UC_X86_REG_RBP,
 UC_X86_REG_RSI,UC_X86_REG_RDI,UC_X86_REG_R8,UC_X86_REG_R9,UC_X86_REG_R10,UC_X86_REG_R11,UC_X86_REG_R12,
 UC_X86_REG_R13,UC_X86_REG_R14,UC_X86_REG_R15,UC_X86_REG_RIP,UC_X86_REG_RFLAGS};
const char* names[] = {"RAX","RCX","RDX","RBX","RSP","RBP","RSI","RDI","R8","R9","R10","R11","R12","R13","R14","R15","RIP","RFLAGS"};
QJsonObject state(uc_engine* uc) {
    QJsonObject result;
    for (int i = 0; i < 18; ++i) { quint64 n = 0; checked(uc_reg_read(uc, ids[i], &n)); result[names[i]] = hex(n); }
    return result;
}
struct Write { quint64 address; QByteArray before; };
struct Context {
    QString reason;
    quint64 pc = 0;
    quint32 size = 0;
    QByteArray instruction;
    std::vector<Write> writes;
};
void stop(uc_engine* uc, Context* context, const QString& message) {
    context->reason = message;
    uc_emu_stop(uc);
}
void code(uc_engine* uc, uint64_t address, uint32_t size, void* opaque) {
    auto* context = static_cast<Context*>(opaque);
    if (!size || size > 15) { stop(uc, context, "Tamanho de instrução inválido"); return; }
    context->pc = address;
    context->size = size;
    context->instruction = QByteArray(size, '\0');
    if (uc_mem_read(uc, address, context->instruction.data(), size) != UC_ERR_OK)
        stop(uc, context, "Falha ao ler bytes da instrução");
    // HLT is a guest boundary in this PoC, never a completed instruction.
    if (context->instruction == QByteArray::fromHex("f4")) stop(uc, context, "HLT: interrupção controlada");
}
void write(uc_engine* uc, uc_mem_type, uint64_t address, int size, int64_t, void* opaque) {
    auto* context = static_cast<Context*>(opaque);
    if (size <= 0 || size > 64 || context->writes.size() >= 1024) {
        stop(uc, context, "Limite de evidências de escrita por instrução"); return;
    }
    QByteArray before(size, '\0');
    if (uc_mem_read(uc, address, before.data(), size) == UC_ERR_OK)
        context->writes.push_back({address, before});
}
bool invalidMemory(uc_engine* uc, uc_mem_type type, uint64_t address, int size, int64_t, void* opaque) {
    auto* context = static_cast<Context*>(opaque);
    stop(uc, context, QString("Acesso inválido à memória: tipo %1, endereço %2, tamanho %3").arg(int(type)).arg(hex(address)).arg(size));
    return false;
}
void syscall(uc_engine* uc, void* opaque) {
    quint64 number = 0;
    uc_reg_read(uc, UC_X86_REG_RAX, &number);
    stop(uc, static_cast<Context*>(opaque), "Chamada externa/syscall não implementada: RAX=" + hex(number));
}
void interrupt(uc_engine* uc, uint32_t number, void* opaque) {
    stop(uc, static_cast<Context*>(opaque), "Interrupção convidada não implementada: " + hex(number));
}
uint32_t input(uc_engine* uc, uint32_t port, int, void* opaque) {
    stop(uc, static_cast<Context*>(opaque), "I/O IN não implementado: porta " + hex(port)); return 0;
}
void output(uc_engine* uc, uint32_t port, int, uint32_t, void* opaque) {
    stop(uc, static_cast<Context*>(opaque), "I/O OUT não implementado: porta " + hex(port));
}
}

QJsonObject executeUnicorn(const std::vector<GuestSegment>& memory, quint64 entry, quint64 stack, ExperimentLimits limits) {
    QElapsedTimer clock; clock.start();
    unsigned major = 0, minor = 0;
    const auto packedVersion=uc_version(&major, &minor);
    QJsonObject result{{"engine", "Unicorn 2.1.4"}, {"engineApiMajor", int(major)}, {"engineApiMinor", int(minor)},
        {"executionMode", "Unicorn x86-64 emulado; sem syscalls do host"}, {"initialExecution", false}};
    result["engineStarted"]=false;
    result["engineVersionPacked"]=int(packedVersion);
    result["guestPageBytes"]=4096;
    result["pagePermissionPolicy"]="Permissões por página de 4096 bytes; união de flags em páginas compartilhadas";
    result["cpuModel"]="Modelo x86-64 padrão do Unicorn; fidelidade específica Zen 2 não comprovada";
    QJsonArray trace, changes;
    int count = 0;
    bool effect = false;
    quint64 last = 0;
    Context context;
    uc_engine* raw = nullptr;
    try {
        checked(uc_open(UC_ARCH_X86, UC_MODE_64, &raw));
        result["engineStarted"]=true;
        std::unique_ptr<uc_engine, decltype(&uc_close)> uc(raw, uc_close);
        // Union permissions only for shared pages; individual logical segments remain
        // reported. A maximum of 64 MiB + 64 KiB guest data is admitted by the loader.
        std::map<quint64, uint32_t> pages;
        for (const auto& segment : memory) {
            const auto end = segment.address + quint64(segment.bytes.size());
            const auto permissions = ((segment.flags & 4) ? UC_PROT_READ : 0) |
                ((segment.flags & 2) ? UC_PROT_WRITE : 0) | ((segment.flags & 1) ? UC_PROT_EXEC : 0);
            for (quint64 page = segment.address & ~quint64(4095); page < end; page += 4096)
                pages[page] |= permissions;
        }
        // One native mapping per contiguous permission run. Mapping thousands of
        // individual pages made preparation disproportionately slow for real ELFs.
        // Keep the exact page permission union, including UC_PROT_NONE regions.
        int mappingRuns=0;
        for(auto it=pages.begin();it!=pages.end();) {
            const auto start=it->first;
            const auto permissions=it->second;
            auto end=start+4096;
            ++it;
            while(it!=pages.end() && it->first==end && it->second==permissions) {
                end+=4096;
                ++it;
            }
            checked(uc_mem_map(uc.get(),start,end-start,permissions));
            ++mappingRuns;
        }
        result["guestMappingRuns"]=mappingRuns;
        result["guestMappedPages"]=double(pages.size());
        for (const auto& segment : memory)
            if (!segment.bytes.isEmpty()) checked(uc_mem_write(uc.get(), segment.address, segment.bytes.constData(), segment.bytes.size()));
        for (int i = 0; i < 18; ++i) { quint64 value = 0; checked(uc_reg_write(uc.get(), ids[i], &value)); }
        quint64 flags = 2;
        checked(uc_reg_write(uc.get(), UC_X86_REG_RFLAGS, &flags));
        checked(uc_reg_write(uc.get(), UC_X86_REG_RSP, &stack));
        checked(uc_reg_write(uc.get(), UC_X86_REG_RIP, &entry));
        result["registersBefore"] = state(uc.get());
        uc_hook hook{};
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_CODE, reinterpret_cast<void*>(code), &context, 1, 0));
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_MEM_WRITE, reinterpret_cast<void*>(write), &context, 1, 0));
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_MEM_INVALID, reinterpret_cast<void*>(invalidMemory), &context, 1, 0));
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_INTR, reinterpret_cast<void*>(interrupt), &context, 1, 0));
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_INSN, reinterpret_cast<void*>(syscall), &context, 1, 0, UC_X86_INS_SYSCALL));
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_INSN, reinterpret_cast<void*>(syscall), &context, 1, 0, UC_X86_INS_SYSENTER));
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_INSN, reinterpret_cast<void*>(input), &context, 1, 0, UC_X86_INS_IN));
        checked(uc_hook_add(uc.get(), &hook, UC_HOOK_INSN, reinterpret_cast<void*>(output), &context, 1, 0, UC_X86_INS_OUT));
        while (count < limits.instructions) {
            const auto remaining = limits.milliseconds - clock.elapsed();
            if (remaining <= 0) { context.reason = "Limite de tempo atingido"; break; }
            const auto before = state(uc.get());
            quint64 pc = 0;
            checked(uc_reg_read(uc.get(), UC_X86_REG_RIP, &pc));
            context.writes.clear(); context.size = 0; context.instruction.clear();
            const auto error = uc_emu_start(uc.get(), pc, UINT64_MAX, quint64(remaining) * 1000, 1);
            const auto after = state(uc.get());
            // A hook can stop before execution. Such an instruction is never counted.
            if (error != UC_ERR_OK || !context.reason.isEmpty() || !context.size) {
                if (context.reason.isEmpty()) context.reason = error != UC_ERR_OK ? QString::fromUtf8(uc_strerror(error)) : "Motor interrompido sem evidência de conclusão";
                trace.append(QJsonObject{{"pc", hex(pc)}, {"bytes", QString::fromLatin1(context.instruction.toHex())},
                    {"decodedByEngine", context.size > 0}, {"executed", false}, {"completionVerified",false},
                    {"executionAttempted",true},{"before", before}, {"afterAttempt", after}});
                break;
            }
            // Unicorn timeout may return OK: query it explicitly before claiming success.
            size_t timedOut = 0;
            checked(uc_query(uc.get(), UC_QUERY_TIMEOUT, &timedOut));
            if (timedOut) { context.reason = "Limite de tempo atingido no motor"; break; }
            bool changed = false;
            for (const auto* name : names)
                if (QString(name) != "RIP" && before[name] != after[name]) changed = true;
            for (const auto& access : context.writes) {
                QByteArray bytes(access.before.size(), '\0');
                checked(uc_mem_read(uc.get(), access.address, bytes.data(), bytes.size()));
                const bool modified = bytes != access.before;
                changed |= modified;
                changes.append(QJsonObject{{"address", hex(access.address)}, {"beforeBytes", QString::fromLatin1(access.before.toHex())},
                    {"afterBytes", QString::fromLatin1(bytes.toHex())}, {"verifiedChange", modified}});
            }
            ++count; last = pc; effect |= changed;
            trace.append(QJsonObject{{"pc", hex(pc)}, {"bytes", QString::fromLatin1(context.instruction.toHex())},
                {"decodedByEngine", true}, {"assembly", "Mnemônico textual não fornecido pelo Unicorn"},
                {"executed", true}, {"effectVerified", changed}, {"before", before}, {"after", after}});
        }
        result["registersAfter"] = state(uc.get());
        if (context.reason.isEmpty()) context.reason = "Limite de instruções atingido";
    } catch (const std::exception& error) {
        context.reason = QString("Falha controlada Unicorn: ") + error.what();
    }
    result["stopReason"] = context.reason;
    result["initialExecution"] = count > 0 && effect;
    result["instructionsExecuted"] = count;
    int decoded=0;
    for(const auto& item:trace)if(item.toObject()["decodedByEngine"].toBool())++decoded;
    result["instructionsDecoded"]=decoded;
    result["effectsVerified"]=effect;
    result["lastExecutedAddress"] = count ? hex(last) : "Nenhuma";
    result["trace"] = trace;
    result["memoryChanges"] = changes;
    result["engineElapsedMs"] = double(clock.elapsed());
    return result;
}
