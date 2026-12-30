// The interpreter. It runs a hook over blocks of up to `blockSize` bullets: each instruction runs over every lane of the block
// before the next one starts, so dispatch costs once per block, and the per-lane loops are plain enough for the compiler to
// vectorise. Every lane performs the same IEEE operations as the scalar evaluator (Eval.hpp), so the results are the same bits
// whatever the vector width. Compiled without floating-point contraction (see CMakeLists.txt).

#include "danmakufu/bullet/Vm.hpp"

#include "danmakufu/bullet/Movement.hpp"
#include "danmakufu/bullet/Random.hpp"
#include "danmakufu/bullet/Eval.hpp"

#include <algorithm>
#include <cassert>
#include <numeric>

namespace danmakufu::bullet {
float emitAngle(const EmitRequest &request, const int i) {
  if (request.count <= 1) return request.angle;
  const float n = static_cast<float>(request.count);
  if (request.arc >= 360.0f) {
    const float step = 360.0f / n;
    return request.angle + step * static_cast<float>(i);
  }
  const float step = request.arc / (n - 1.0f);
  const float first = request.angle - request.arc * 0.5f;
  return first + step * static_cast<float>(i);
}

namespace {
constexpr size_t B = Vm::blockSize;

struct EmitKey {
  uint32_t lane;
  uint32_t sequence;
};
} // namespace

void Vm::run(const CompiledProgram &program, const Hook hook, ExecContext &context) {
  const HookCode &code = program.hook(hook);
  if (!code.present || code.code.empty() || context.count == 0) return;

  m_registers.assign(static_cast<size_t>(code.registers) * B, 0);
  m_masks.assign(static_cast<size_t>(code.maskDepth + 1) * B, 0);

  std::array<uint32_t, B> rows{};
  std::array<uint16_t, B> localEmitted{};
  std::vector<EmitKey> keys;

  auto column = [&](const int c) -> uint32_t * {
    uint32_t *data = context.columns[static_cast<size_t>(c)];
    assert(data && "the host must provide every column the program reads or writes");
    return data;
  };

  for (size_t base = 0; base < context.count; base += B) {
    const size_t n = std::min(B, context.count - base);
    for (size_t i = 0; i < n; ++i) rows[i] = context.rows ? context.rows[base + i] : static_cast<uint32_t>(base + i);
    std::fill_n(m_masks.begin(), B, uint8_t{0});
    std::fill_n(m_masks.begin(), n, uint8_t{1});
    localEmitted.fill(0);
    m_blockEmits.clear();
    keys.clear();

    int depth = 0;
    size_t pc = 0;
    uint32_t sequence = 0;
    const std::vector<Instr> &instrs = code.code;
    while (pc < instrs.size()) {
      const Instr &in = instrs[pc];
      uint32_t *A = &m_registers[static_cast<size_t>(in.a) * B];
      const uint32_t *Rb = &m_registers[static_cast<size_t>(in.b) * B];
      const uint32_t *Rc = &m_registers[static_cast<size_t>(in.c) * B];
      const uint32_t *Rd = &m_registers[static_cast<size_t>(in.d) * B];
      const uint8_t *mask = &m_masks[static_cast<size_t>(depth) * B];

      switch (in.op) {
      case Op::Const: std::fill_n(A, n, in.imm); break;
      case Op::Mov: std::copy_n(Rb, n, A); break;
      case Op::Store:
        for (size_t i = 0; i < n; ++i)
          if (mask[i]) A[i] = Rb[i];
        break;

#define BP_UNARY(NAME)                                                                                                         \
  case Op::NAME:                                                                                                               \
    for (size_t i = 0; i < n; ++i) A[i] = eval::scalar(Op::NAME, Rb[i], 0, 0);                                                \
    break;
#define BP_BINARY(NAME)                                                                                                        \
  case Op::NAME:                                                                                                               \
    for (size_t i = 0; i < n; ++i) A[i] = eval::scalar(Op::NAME, Rb[i], Rc[i], 0);                                            \
    break;

        BP_BINARY(FAdd)
        BP_BINARY(FSub)
        BP_BINARY(FMul)
        BP_BINARY(FDiv)
        BP_UNARY(FNeg)
        BP_UNARY(FAbs)
        BP_UNARY(FSign)
        BP_UNARY(FFloor)
        BP_UNARY(FCeil)
        BP_UNARY(FRound)
        BP_UNARY(FFract)
        BP_BINARY(FMod)
        BP_BINARY(FMin)
        BP_BINARY(FMax)
        BP_UNARY(FSqrt)
        BP_UNARY(FSin)
        BP_UNARY(FCos)
        BP_UNARY(FTan)
        BP_UNARY(FAsin)
        BP_UNARY(FAcos)
        BP_UNARY(FAtan)
        BP_BINARY(FAtan2)
        BP_BINARY(FPow)
        BP_UNARY(FExp)
        BP_UNARY(FLog)
        BP_BINARY(IAdd)
        BP_BINARY(ISub)
        BP_BINARY(IMul)
        BP_BINARY(IDiv)
        BP_BINARY(IMod)
        BP_UNARY(INeg)
        BP_UNARY(IAbs)
        BP_BINARY(IMin)
        BP_BINARY(IMax)
        BP_BINARY(FEq)
        BP_BINARY(FNe)
        BP_BINARY(FLt)
        BP_BINARY(FLe)
        BP_BINARY(IEq)
        BP_BINARY(INe)
        BP_BINARY(ILt)
        BP_BINARY(ILe)
        BP_BINARY(And)
        BP_BINARY(Or)
        BP_UNARY(Not)
        BP_UNARY(IToF)
        BP_UNARY(FToI)
        BP_UNARY(FToB)
#undef BP_UNARY
#undef BP_BINARY

      case Op::Select:
        for (size_t i = 0; i < n; ++i) A[i] = Rb[i] != 0 ? Rc[i] : Rd[i];
        break;

      case Op::LoadCol: {
        const uint32_t *data = column(static_cast<int>(in.imm));
        for (size_t i = 0; i < n; ++i) A[i] = data[rows[i]];
        break;
      }
      case Op::StoreCol: {
        uint32_t *data = column(static_cast<int>(in.imm));
        for (size_t i = 0; i < n; ++i)
          if (mask[i]) data[rows[i]] = Rb[i];
        break;
      }
      case Op::LoadState: {
        const uint32_t *data = context.state[in.imm];
        for (size_t i = 0; i < n; ++i) A[i] = data[rows[i]];
        break;
      }
      case Op::StoreState: {
        uint32_t *data = context.state[in.imm];
        for (size_t i = 0; i < n; ++i)
          if (mask[i]) data[rows[i]] = Rb[i];
        break;
      }
      case Op::LoadUniform: {
        const uint32_t *index = column(static_cast<int>(Column::BatchIndex));
        const size_t stride = static_cast<size_t>(program.batchSlots);
        for (size_t i = 0; i < n; ++i) A[i] = context.batchUniforms[index[rows[i]] * stride + in.imm];
        break;
      }
      case Op::LoadGroupUniform: {
        const uint32_t *index = column(static_cast<int>(Column::GroupIndex));
        const size_t stride = static_cast<size_t>(program.groupSlots);
        for (size_t i = 0; i < n; ++i) A[i] = context.groupUniforms[index[rows[i]] * stride + in.imm];
        break;
      }
      case Op::LoadGlobal: std::fill_n(A, n, context.globals[in.imm]); break;
      case Op::LoadStyle: {
        const uint32_t id = in.imm < context.styles.size() ? static_cast<uint32_t>(context.styles[in.imm]) : 0xFFFFFFFFu;
        std::fill_n(A, n, id);
        break;
      }
      case Op::Rand: {
        const uint32_t *seed = column(static_cast<int>(Column::Seed));
        for (size_t i = 0; i < n; ++i) A[i] = eval::u(randUnit(seed[rows[i]], eval::i(Rb[i])));
        break;
      }
      case Op::NearestEnemy: {
        uint32_t *outY = &m_registers[static_cast<size_t>(in.b) * B];
        const size_t enemies = context.enemies.size() / 2;
        for (size_t i = 0; i < n; ++i) {
          const float px = eval::f(Rc[i]);
          const float py = eval::f(Rd[i]);
          float bestX = px;
          float bestY = py;
          float bestDistance = 0;
          bool found = false;
          for (size_t e = 0; e < enemies; ++e) {
            const float ex = context.enemies[e * 2];
            const float ey = context.enemies[e * 2 + 1];
            const float dx = ex - px;
            const float dy = ey - py;
            const float xx = dx * dx;
            const float yy = dy * dy;
            const float distance = xx + yy;
            if (!found || distance < bestDistance) {
              found = true;
              bestDistance = distance;
              bestX = ex;
              bestY = ey;
            }
          }
          A[i] = eval::u(bestX);
          outY[i] = eval::u(bestY);
        }
        break;
      }
      case Op::SyncPolar:
      case Op::SyncCartesian: {
        uint32_t *speed = column(static_cast<int>(Column::Speed));
        uint32_t *angle = column(static_cast<int>(Column::Angle));
        uint32_t *vx = column(static_cast<int>(Column::VelocityX));
        uint32_t *vy = column(static_cast<int>(Column::VelocityY));
        uint32_t *mode = column(static_cast<int>(Column::MoveMode));
        const bool polar = in.op == Op::SyncPolar;
        for (size_t i = 0; i < n; ++i) {
          if (!mask[i]) continue;
          const uint32_t row = rows[i];
          MovementState s;
          s.speed = eval::f(speed[row]);
          s.angle = eval::f(angle[row]);
          s.vx = eval::f(vx[row]);
          s.vy = eval::f(vy[row]);
          if (polar) {
            syncPolar(s);
            vx[row] = eval::u(s.vx);
            vy[row] = eval::u(s.vy);
          } else {
            syncCartesian(s);
            speed[row] = eval::u(s.speed);
            angle[row] = eval::u(s.angle);
          }
          mode[row] = polar ? 0u : 1u;
        }
        break;
      }
      case Op::MaskPush:
      case Op::MaskElse: {
        const bool push = in.op == Op::MaskPush;
        const uint8_t *parent = &m_masks[static_cast<size_t>(push ? depth : depth - 1) * B];
        uint8_t *next = &m_masks[static_cast<size_t>(push ? depth + 1 : depth) * B];
        const uint32_t *cond = A;
        uint8_t any = 0;
        for (size_t i = 0; i < n; ++i) {
          const uint8_t taken = (cond[i] != 0) == push ? 1 : 0;
          next[i] = parent[i] & taken;
          any |= next[i];
        }
        if (push) ++depth;
        if (!any) {
          pc = in.imm;
          continue;
        }
        break;
      }
      case Op::MaskPop: --depth; break;
      case Op::Emit: {
        const EmitDesc &desc = program.emits[in.imm];
        const uint32_t *seed = column(static_cast<int>(Column::Seed));
        const uint32_t *age = column(static_cast<int>(Column::Age));
        auto regAt = [&](const uint16_t r) { return &m_registers[static_cast<size_t>(r) * B]; };
        for (size_t i = 0; i < n; ++i) {
          if (!mask[i]) continue;
          const uint32_t row = rows[i];
          const int32_t count = eval::i(regAt(desc.count)[i]);
          if (count <= 0) continue;
          uint16_t &emitted = context.emitted ? context.emitted[row] : localEmitted[i];
          const int limit = program.emitLimit;
          if (emitted >= limit || static_cast<int>(emitted) + count > limit) {
            if (context.diagnostics) context.diagnostics->droppedEmits += static_cast<uint64_t>(count);
            emitted = static_cast<uint16_t>(limit);
            continue;
          }
          EmitRequest request;
          request.bullet = row;
          request.style = eval::i(regAt(desc.style)[i]);
          request.program = desc.program;
          request.x = eval::f(regAt(desc.x)[i]);
          request.y = eval::f(regAt(desc.y)[i]);
          request.speed = eval::f(regAt(desc.speed)[i]);
          request.angle = eval::f(regAt(desc.angle)[i]);
          request.count = count;
          request.arc = desc.shape ? eval::f(regAt(desc.arc)[i]) : 0.0f;
          request.seed = emitSeed(seed[row], eval::i(age[row]), emitted);
          request.uniformCount = desc.uniformCount;
          for (int lane = 0; lane < desc.uniformLanes; ++lane) {
            uint32_t bits = regAt(desc.uniformRegs[static_cast<size_t>(lane)])[i];
            if (desc.intToFloatLanes & (1u << lane)) bits = eval::u(static_cast<float>(eval::i(bits)));
            request.uniforms[static_cast<size_t>(lane)] = bits;
          }
          emitted = static_cast<uint16_t>(emitted + count);
          keys.push_back({static_cast<uint32_t>(i), sequence++});
          m_blockEmits.push_back(request);
        }
        break;
      }
      }
      ++pc;
    }

    // A block's emits come out by bullet, then in each bullet's own order
    if (!m_blockEmits.empty() && context.emits) {
      std::vector<uint32_t> order(m_blockEmits.size());
      std::iota(order.begin(), order.end(), 0u);
      std::ranges::stable_sort(order, [&](const uint32_t x, const uint32_t y) { return keys[x].lane < keys[y].lane; });
      for (const uint32_t index : order) {
        EmitRequest request = m_blockEmits[index];
        request.order = static_cast<uint32_t>(context.emits->size());
        context.emits->push_back(request);
      }
    }
  }
}
} // namespace danmakufu::bullet
