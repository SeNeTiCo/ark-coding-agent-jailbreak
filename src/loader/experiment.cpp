#include "loader/experiment.hpp"
#include "loader/pkg_reader.hpp"
#include "loader/guest_memory.hpp"
#include "execution/unicorn_runner.hpp"
#include "loader/self_reader.hpp"
#include "loader/pfs_reader.hpp"
#include "loader/fih_reader.hpp"
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QJsonArray>
#include <QRegularExpression>
#include <array>
#include <limits>
#include <stdexcept>
#include <vector>
#include <algorithm>
#ifdef Q_OS_WIN
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#endif

namespace {
using U = quint64;
constexpr U MaxBytes = 64 * 1024 * 1024;
QString hex(U n) { return "0x" + QString::number(n, 16); }
struct Stop { QString reason; };
void require(bool ok, const QString& reason) { if (!ok) throw Stop{reason}; }
U number(const QByteArray& bytes, U offset, int length) {
    require(offset <= U(bytes.size()) && U(length) <= U(bytes.size()) - offset, "Estrutura truncada ou offset fora do arquivo");
    U result = 0;
    for (int i = 0; i < length; ++i) result |= U(quint8(bytes[qsizetype(offset + i)])) << (i * 8);
    return result;
}
using Segment = GuestSegment;
QJsonObject hostMemory() {
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb = sizeof(counters);
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return {{"workingSetBytes", double(counters.WorkingSetSize)}, {"processPeakWorkingSetBytes", double(counters.PeakWorkingSetSize)}};
#endif
    return {{"measurement", "Indisponível"}};
}
}

QJsonObject runExperiment(const QString& source, ExperimentLimits limits) {
    QElapsedTimer clock;
    clock.start();
    const auto memoryBefore = hostMemory();
    QJsonObject report{{"source", source}, {"formatRecognized", false}, {"structureRead", false},
        {"memoryLoaded", false}, {"initialExecution", false}, {"fullGameExecution", "Não comprovada"},
        {"executionMode", "Interpretador C++ isolado; nenhum código convidado executado pelo host"},
        {"instructionLimit", limits.instructions}, {"timeLimitMs", limits.milliseconds},
        {"importCompatibility", "Consultar indicador independente da biblioteca"}};
    report["engineRequested"] = limits.unicorn ? "Unicorn 2.1.4" : "Interpretador de referência";
    report["engine"]="Não iniciado";
    report["engineStarted"]=false;
    report["inputCategory"] = limits.inputCategory;
    report["provenancePolicy"] = "Categoria declarada pelo chamador; autenticidade não inferida do conteúdo";
    report["executableLocated"] = false;
    QJsonArray segmentsJson, trace, dependencies, changes;
    U allocated = 0, rip = 0, last = 0;
    int executed = 0;
    bool effectVerified = false;
    std::array<U, 8> registers{};
    auto state = [&] {
        QJsonObject result{{"RIP", hex(rip)}, {"RFLAGS", "0x2"}};
        const char* names[] = {"RAX", "RCX", "RDX", "RBX", "RSP", "RBP", "RSI", "RDI"};
        for (int i = 0; i < 8; ++i) result[names[i]] = hex(registers[i]);
        return result;
    };
    try {
        require(limits.instructions >= 0 && limits.instructions <= 100000 && limits.milliseconds >= 0 && limits.milliseconds <= 10000,
                "Limites fora do intervalo permitido");
        QString executable = source;
        if (QFileInfo(source).isDir()) {
            const QDir root(source);
            executable = root.filePath("eboot.bin");
            if (!QFileInfo::exists(executable)) {
                const auto candidates = root.entryList({"*.elf", "*.self"}, QDir::Files, QDir::Name);
                require(candidates.size() == 1, "Executável principal ausente ou ambíguo na raiz");
                executable = root.filePath(candidates.first());
            }
        }
        report["executable"] = executable;
        QFile file(executable);
        require(file.open(QIODevice::ReadOnly), "Não foi possível ler o arquivo selecionado");
        const qint64 originalFileSize=file.size();
        const auto originalModified=QFileInfo(file).lastModified();
        QElapsedTimer hashClock; hashClock.start();
        QCryptographicHash hash(QCryptographicHash::Sha256);
        while(!file.atEnd()) {
            const auto chunk=file.read(1024*1024);
            require(!chunk.isEmpty(),"Falha durante hash do arquivo de origem");
            hash.addData(chunk);
        }
        require(file.size()==originalFileSize && QFileInfo(file).lastModified()==originalModified,"Arquivo de origem alterado durante o hash");
        report["sourceSha256"]=QString::fromLatin1(hash.result().toHex());
        report["sourceHashScope"]="Arquivo de origem completo, leitura em blocos de 1 MiB";
        report["sourceHashMs"]=double(hashClock.elapsed());
        report["sourceFileBytes"]=double(originalFileSize);
        require(file.seek(0),"Falha ao reposicionar arquivo após hash");
        const auto header = file.peek(64);
        report["headerHex"] = QString::fromLatin1(header.toHex());
        QByteArray bytes;
        if (header.startsWith(QByteArray::fromHex("7f464948"))) {
            report["format"]="PKG PS5 FIH";
            report["formatRecognized"]=true;
            bytes=readFihExecutable(file,report);
        } else if(header.size()>=16 && number(header,8,8)==20130315) {
            report["format"]="PFS";
            report["formatRecognized"]=true;
            bytes=readPfsExecutable(file,0,U(file.size()),report);
        } else if(header.startsWith(QByteArray::fromHex("5414f5ee")) || header.startsWith(QByteArray::fromHex("4f153d1d"))) {
            report["format"]="SELF";
            report["formatRecognized"]=true;
            require(U(file.size())<=MaxBytes,"SELF acima do limite de 64 MiB");
            bytes=file.read(MaxBytes+1);
        } else if (header.startsWith(QByteArray::fromHex("7f434e54"))) {
            report["format"] = "PKG: assinatura CNT reconhecida (layout PS4; PS5 não inferido)";
            report["formatRecognized"] = true;
            bytes = readPkgExecutable(file, report);
            report["executable"] = executable + "::" + report["pkgExecutableName"].toString();
            report["format"] = "PKG CNT: executável localizado, formato interno a verificar";
        } else if (header.startsWith(QByteArray::fromHex("7f454c46"))) {
            report["format"] = "ELF";
            report["formatRecognized"] = true;
            require(file.size() >= 64 && U(file.size()) <= MaxBytes, "Arquivo ELF truncado ou acima do limite de 64 MiB");
            bytes = file.read(MaxBytes + 1);
            require(bytes.size() == file.size() && U(bytes.size()) <= MaxBytes, "Leitura incompleta ou arquivo alterado durante leitura");
        } else {
            report["format"] = "Não suportado ou protegido";
            throw Stop{ "ELF acessível não encontrado. Extração de PKG e leitura de SELF/estruturas protegidas não implementadas; nenhuma descriptografia realizada." };
        }
        report["sourceFormat"]=report["format"];
        if(bytes.startsWith(QByteArray::fromHex("5414f5ee")) || bytes.startsWith(QByteArray::fromHex("4f153d1d")))
            bytes=readSelfElf(bytes,report);
        require(bytes.startsWith(QByteArray::fromHex("7f454c46")),"Executável localizado não possui ELF acessível");
        report["executableLocated"]=true;
        report["executableFormat"]="ELF64";
        report["sha256"] = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
        report["hashScope"] = "Arquivo ELF completo";
        require(number(bytes, 4, 1) == 2 && number(bytes, 5, 1) == 1 && number(bytes, 6, 1) == 1,
                "Somente ELF64 little-endian versão 1 é suportado");
        const auto type = number(bytes, 16, 2), machine = number(bytes, 18, 2);
        report["elfType"] = int(type);
        report["machine"] = int(machine);
        require(machine == 62, "Arquitetura diferente de x86-64");
        require((type == 2 || type == 3 || type==0xfe10 || type==0xfe18) && number(bytes, 20, 4) == 1 && number(bytes, 52, 2) == 64,
                "Tipo ou cabeçalho ELF não suportado");
        rip = number(bytes, 24, 8);
        const U bias=(type==3 || type==0xfe18)?0x400000:0;
        require(rip<=0x800000000000ULL-bias,"Ponto de entrada fora do espaço convidado");
        rip+=bias;
        report["loadBias"]="0x"+QString::number(bias,16);
        report["entryAbi"]="Registradores zerados e pilha privada; payload_args PS5, TLS e serviços de console não fornecidos";
        report["relocations"]="Resolução de símbolos/relocations não aplicada; limites registrados ao alcançar dependências";
        report["entryPoint"] = hex(rip);
        const auto phoff = number(bytes, 32, 8), stride = number(bytes, 54, 2), count = number(bytes, 56, 2);
        require(stride == 56 && count > 0 && count <= 256 && phoff <= U(bytes.size()) && count * stride <= U(bytes.size()) - phoff,
                "Tabela de segmentos inválida ou truncada");
        std::vector<Segment> memory;
        struct FileSegment { U address, offset, size; };
        std::vector<FileSegment> fileSegments;
        std::vector<std::pair<U, U>> dynamicTables;
        for (U i = 0; i < count; ++i) {
            const auto p = phoff + i * stride;
            const auto kind = number(bytes, p, 4), flags = number(bytes, p + 4, 4);
            const auto offset = number(bytes, p + 8, 8), originalAddress = number(bytes, p + 16, 8);
            require(originalAddress<=0x800000000000ULL-bias,"Endereço ELF fora do espaço convidado");
            const auto address=originalAddress+bias;
            const auto diskSize = number(bytes, p + 32, 8), memSize = number(bytes, p + 40, 8), align = number(bytes, p + 48, 8);
            if (kind == 2) {
                require(offset <= U(bytes.size()) && diskSize <= U(bytes.size()) - offset && diskSize <= 65536 && diskSize % 16 == 0,
                        "Tabela PT_DYNAMIC truncada ou acima do limite");
                dynamicTables.emplace_back(offset, diskSize);
            }
            if (kind == 3) {
                require(offset <= U(bytes.size()) && diskSize <= U(bytes.size()) - offset && diskSize <= 4096, "PT_INTERP inválido");
                dependencies.append(QString::fromUtf8(bytes.mid(offset, diskSize)).remove(QChar(0)));
            }
            if (kind != 1) continue;
            require(diskSize <= memSize && offset <= U(bytes.size()) && diskSize <= U(bytes.size()) - offset,
                    "Segmento PT_LOAD truncado ou filesz maior que memsz");
            require(memSize <= MaxBytes - allocated && address <= 0x800000000000ULL && memSize <= 0x800000000000ULL - address,
                    "Limite de memória ou overflow de endereço");
            require(align <= 1 || ((align & (align - 1)) == 0 && address % align == offset % align), "Alinhamento PT_LOAD inválido");
            for (const auto& previous : memory)
                require(!memSize || !previous.bytes.size() || address >= previous.address + U(previous.bytes.size()) ||
                        previous.address >= address + memSize, "Segmentos sobrepostos não suportados");
            QByteArray data(qsizetype(memSize), '\0');
            if (diskSize) std::copy_n(bytes.constData() + offset, qsizetype(diskSize), data.data());
            fileSegments.push_back({address,offset,diskSize});
            memory.push_back({address, quint32(flags), std::move(data)});
            allocated += memSize;
            segmentsJson.append(QJsonObject{{"address", hex(address)}, {"offset", hex(offset)}, {"fileBytes", double(diskSize)},
                {"memoryBytes", double(memSize)}, {"flags", int(flags)}, {"bssZeroInitialized", true}});
        }
        require(!memory.empty(), "Nenhum segmento PT_LOAD encontrado");
        report["structureRead"] = true;
        report["structureScope"] = "Cabeçalho ELF64 e segmentos PT_LOAD; sem resolução de bibliotecas/relocations";
        auto region = [&](U address, U length, quint32 permission) -> Segment& {
            for (auto& segment : memory)
                if (address >= segment.address && address - segment.address <= U(segment.bytes.size()) &&
                    length <= U(segment.bytes.size()) - (address - segment.address) && (segment.flags & permission) == permission)
                    return segment;
            throw Stop{ "Acesso inválido ou permissão ausente no endereço " + hex(address) };
        };
        for (const auto& [offset, size] : dynamicTables) {
            U stringsAddress = 0, stringsSize = 0;
            std::vector<U> needed;
            bool terminated = false;
            for (U p = offset; p < offset + size; p += 16) {
                const auto tag = number(bytes, p, 8), value = number(bytes, p + 8, 8);
                if (tag == 0) { terminated = true; break; }
                if (tag == 1) needed.push_back(value);
                if (tag == 5) { require(value<=0x800000000000ULL-bias,"DT_STRTAB fora do espaço convidado"); stringsAddress = value+bias; }
                if (tag == 10) stringsSize = value;
            }
            require(terminated, "PT_DYNAMIC sem terminador DT_NULL");
            if (!needed.empty()) {
                require(stringsSize > 0 && stringsSize <= 1024 * 1024, "Tabela de strings dinâmica ausente ou acima do limite");
                // Dependency names are ELF file metadata, not a guest memory access.
                // PS5 may declare the DYNLIBDATA-backed PT_LOAD with flags == 0.
                // Read its validated file bytes without granting the guest read permission.
                QByteArray data;
                for(const auto& segment:fileSegments) {
                    if(stringsAddress>=segment.address && stringsAddress-segment.address<=segment.size &&
                        stringsSize<=segment.size-(stringsAddress-segment.address)) {
                        data=bytes.mid(qsizetype(segment.offset+stringsAddress-segment.address),qsizetype(stringsSize));
                        break;
                    }
                }
                require(U(data.size())==stringsSize,"Tabela de strings dinâmica fora dos bytes ELF acessíveis");
                for (const auto index : needed) {
                    require(index < stringsSize, "DT_NEEDED fora da tabela de strings");
                    const auto end = data.indexOf('\0', qsizetype(index));
                    require(end >= 0 && end - qsizetype(index) <= 4096, "Nome DT_NEEDED inválido");
                    dependencies.append(QJsonObject{{"kind", "DT_NEEDED"}, {"name", QString::fromUtf8(data.mid(index, end-index))},
                        {"resolved", false}});
                }
            }
        }
        region(rip, 1, 1);
        report["memoryLoaded"] = true;
        // Private stack. No system calls, native jumps, host pointers or guest FFI.
        constexpr U stackAddress = 0x7fff00000000ULL;
        for (const auto& segment : memory)
            require(segment.address + U(segment.bytes.size()) <= stackAddress || segment.address >= stackAddress + 65536,
                    "Segmento conflita com a pilha experimental");
        memory.push_back({stackAddress, 6, QByteArray(65536, '\0')});
        registers[4] = stackAddress + 65536 - 16;
        allocated += 65536;
        report["registersBefore"] = state();
        if (limits.unicorn) {
            auto remaining = limits;
            remaining.milliseconds = limits.milliseconds;
            const auto execution = executeUnicorn(memory, rip, registers[4], remaining);
            for (auto it = execution.begin(); it != execution.end(); ++it) report[it.key()] = it.value();
            report["experimentCriteriaMet"] = report["structureRead"].toBool() && report["memoryLoaded"].toBool() && report["initialExecution"].toBool();
            report["manualApproval"] = "Pendente: requer validação manual";
            report["segments"] = segmentsJson;
            report["dependencies"] = dependencies;
            report["elapsedMs"] = double(clock.elapsed());
            report["guestAllocatedBytes"] = double(allocated);
            report["hostRamBefore"] = memoryBefore;
            report["hostRamAfter"] = hostMemory();
            return report;
        }
        report["engine"]="Interpretador de referência";
        report["engineStarted"]=true;
        QElapsedTimer executionClock; executionClock.start();
        while (executed < limits.instructions) {
            require(executionClock.elapsed() < limits.milliseconds, "Limite de tempo atingido");
            const U pc = rip;
            auto fetch = [&](int offset, int length) {
                require(pc <= std::numeric_limits<U>::max() - U(offset) - U(length), "Overflow do contador de instruções");
                auto& segment = region(pc + offset, length, 1);
                return number(segment.bytes, pc + offset - segment.address, length);
            };
            const auto before = state();
            const auto opcode = fetch(0, 1);
            int length = 0;
            QString mnemonic;
            bool changed = false;
            if (opcode >= 0xb8 && opcode <= 0xbf) {
                const U value = fetch(1, 4);
                const int reg = int(opcode - 0xb8);
                changed = registers[reg] != value;
                registers[reg] = value;
                length = 5;
                mnemonic = "MOV r32, imm32 (zero extend)";
                require(registers[reg] == value, "Falha na verificação do registrador");
            } else if (opcode == 0x48 && fetch(1, 1) >= 0xb8 && fetch(1, 1) <= 0xbf) {
                const int reg = int(fetch(1, 1) - 0xb8);
                const U value = fetch(2, 8);
                changed = registers[reg] != value;
                registers[reg] = value;
                length = 10;
                mnemonic = "MOV r64, imm64";
                require(registers[reg] == value, "Falha na verificação do registrador");
            } else if (opcode == 0x48 && fetch(1, 1) == 0xa3) {
                const U destination = fetch(2, 8);
                auto& segment = region(destination, 8, 2);
                const auto index = destination - segment.address;
                const U previous = number(segment.bytes, index, 8);
                for (int b = 0; b < 8; ++b) segment.bytes[qsizetype(index + b)] = char(registers[0] >> (b * 8));
                const U after = number(segment.bytes, index, 8);
                require(after == registers[0], "Falha na verificação da memória");
                changed = previous != after;
                changes.append(QJsonObject{{"address", hex(destination)}, {"before", hex(previous)}, {"after", hex(after)}});
                length = 10;
                mnemonic = "MOV moffs64, RAX";
            } else if (opcode == 0x90) {
                length = 1;
                mnemonic = "NOP";
            } else {
                report["unsupportedOpcode"] = hex(opcode);
                throw Stop{ "Instrução não suportada em " + hex(pc) + ": " + hex(opcode) };
            }
            auto& code = region(pc, length, 1);
            const auto raw = code.bytes.mid(qsizetype(pc - code.address), length).toHex();
            rip += length;
            ++executed;
            last = pc;
            effectVerified |= changed;
            trace.append(QJsonObject{{"pc", hex(pc)}, {"bytes", QString::fromLatin1(raw)}, {"decoded", mnemonic},
                {"executed", true}, {"dataEffectVerified", changed}, {"before", before}, {"after", state()}});
        }
        report["stopReason"] = "Limite de instruções atingido";
    } catch (const Stop& stop) {
        report["stopReason"] = stop.reason;
    } catch (const std::exception& error) {
        report["stopReason"] = QString("Falha controlada: ") + error.what();
    }
    report["initialExecution"] = executed > 0 && effectVerified;
    report["experimentCriteriaMet"] = report["structureRead"].toBool() && report["memoryLoaded"].toBool() && executed > 0 && effectVerified;
    report["manualApproval"] = "Pendente: requer validação manual do usuário";
    report["instructionsExecuted"] = executed;
    report["instructionsDecoded"]=trace.size();
    report["effectsVerified"]=effectVerified;
    report["lastExecutedAddress"] = executed ? hex(last) : QString("Nenhuma");
    report["registersAfter"] = state();
    report["segments"] = segmentsJson;
    report["dependencies"] = dependencies;
    report["trace"] = trace;
    report["memoryChanges"] = changes;
    report["elapsedMs"] = double(clock.elapsed());
    report["guestAllocatedBytes"] = double(allocated);
    report["hostRamBefore"] = memoryBefore;
    report["hostRamAfter"] = hostMemory();
    report["hostRamMeasurement"] = "Working set do processo Windows antes/depois; pico é do processo inteiro, não exclusivo do teste";
    return report;
}
