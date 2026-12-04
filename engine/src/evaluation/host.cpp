#include "json.hpp"
#include "material.hpp"
#include "material_pst.hpp"
#include "snapshot.hpp"
#include "ie4_session.hpp"
#include <cstdio>
#ifndef __EMSCRIPTEN__
#include "ie_provider_hashes.hpp"
#endif
#include <array>
#include <chess_lab/evaluation.hpp>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <atomic>
#include <picosha2/picosha2.h>
#ifndef __EMSCRIPTEN__
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#endif
namespace chess_lab {
using namespace eval_detail;
namespace {
std::string digest(const std::string &bytes) {
  return picosha2::hash256_hex_string(bytes);
}
void check(ChessEvalStatus s, const std::array<char, 4096> &e) {
  // An empty diagnostic is already terminated and valid UTF-8. Only the known
  // success status may bypass the full diagnostic validation below.
  if (s == CHESS_EVAL_OK && e.front() == '\0')
    return;
  require(std::memchr(e.data(), 0, e.size()), "unterminated diagnostic");
  // JSON escaping validates the entire UTF-8 diagnostic without interpreting
  // it.
  auto text = std::string(e.data());
  (void)Json(text).dump();
  if (s < 0 || s > 8)
    throw EvaluationError("unknown evaluator status");
  if (s != 0)
    throw EvaluationError("evaluator status " + std::to_string(s) + ": " +
                          text);
  require(text.empty(), "diagnostic must be empty on success");
}
template <class Call> Json fetch(Call call, uint64_t limit=1048576) {
  std::array<char, 4096> error{};
  uint64_t size = 0;
  auto status = call(nullptr, 0, &size, error.data(), error.size());
  check(status, error);
  require(size > 1 && size <= limit, "JSON output exceeds limit");
  std::vector<char> buffer(size, '\x7f');
  uint64_t again = 0;
  error.fill(0);
  status = call(buffer.data(), size, &again, error.data(), error.size());
  check(status, error);
  require(again == size && buffer.back() == 0 &&
              std::strlen(buffer.data()) == size - 1,
          "inconsistent JSON output length");
  return parse(std::string_view(buffer.data(), size - 1));
}
void digest_valid(const std::string &d) {
  require(d.size() == 64 && d.find_first_not_of("0123456789abcdef") == d.npos,
          "artifact SHA-256 required");
}
} // namespace
struct EvaluatorModule::State {
  ChessEvalApi api{};
  Json metadata, parameters;
  std::string artifact, provider;
  unsigned ie_kind=0; // internal, never derived from advertised metadata alone
#ifndef __EMSCRIPTEN__
#ifdef _WIN32
  HMODULE library = nullptr;
  ~State() {
    if (library)
      FreeLibrary(library);
  }
#else
  void *library = nullptr;
  ~State() {
    if (library)
      dlclose(library);
  }
#endif
#endif
  void negotiate(ChessEvalGetApiFn entry) {
    require(entry, "missing evaluator entry point");
    std::array<char, 4096> error{};
    check(entry(CHESS_EVAL_ABI_MAJOR,CHESS_EVAL_ABI_MINOR,&api,sizeof api,error.data(),error.size()),error);
    require(api.abi_major==CHESS_EVAL_ABI_MAJOR && api.abi_minor==0 && api.struct_size==sizeof api,"inconsistent ABI v2 table");
    require(api.get_module_info_json && api.get_parameter_schema_json &&
                api.create_evaluator && api.get_effective_configuration_json &&
                api.evaluate && api.destroy_evaluator,
            "null API function");
    metadata = fetch(api.get_module_info_json);
    require(metadata.is_object(), "metadata object");
    for (auto key : {"module_id", "display_name", "module_version",
                     "description", "score_units"})
      require(metadata.at(key).is_string() &&
                  !metadata.at(key).get<std::string>().empty(),
              "invalid metadata string");
    for (auto key : {"parameter_schema_version", "required_snapshot_major",
                     "minimum_snapshot_minor"})
      require(metadata.at(key).is_number_integer() &&
                  metadata.at(key).get<double>() >= 0,
              "invalid metadata version");
    require(metadata["parameter_schema_version"] == 1,
            "unsupported schema version");
    require(metadata["required_snapshot_major"] == 1 &&
                metadata["minimum_snapshot_minor"] == 0,
            "incompatible snapshot requirements");
    require(metadata["score_units"]=="centipawns", "ABI v2 requires centipawns");
    parameters = fetch(api.get_parameter_schema_json);
    schema(parameters);
  }
};
struct Evaluator::Impl {
  std::shared_ptr<EvaluatorModule::State> module;
  ChessEvalHandle handle = nullptr;
  EvaluationIdentity id;
  mutable std::mutex mutex;
  std::atomic<bool> usable{true};
  ~Impl() {
    if (handle)
      module->api.destroy_evaluator(handle);
  }
};
std::string evaluator_artifact_sha256(const std::string &path) {
  std::ifstream stream(path, std::ios::binary);
  require(bool(stream), "cannot read evaluator artifact");
  picosha2::hash256_one_by_one hash;
  // Keep bulk I/O off the stack: wasm32's default stack is only 64 KiB.
  std::vector<char> data(65536);
  while (stream) {
    stream.read(data.data(), data.size());
    hash.process(data.begin(), data.begin() + stream.gcount());
  }
  require(stream.eof(), "artifact read error");
  hash.finish();
  return picosha2::get_hash_hex_string(hash);
}
EvaluatorModule EvaluatorModule::provider(ChessEvalGetApiFn entry,
                                          const std::string &artifact,
                                          const std::string &name) {
  digest_valid(artifact);
  require(!name.empty(), "provider identity required");
  auto s = std::make_shared<State>();
  s->artifact = artifact;
  s->provider = name;
  s->negotiate(entry);
  if(entry==chess_lab_material_provider) s->ie_kind=1;
  else if(entry==chess_lab_e1_provider) s->ie_kind=5;
  return EvaluatorModule(s);
}
EvaluatorModule EvaluatorModule::bundled(const std::string &name,
                                         const std::string &wasm) {
  if (name == "default" || name == "material-v2")
    return provider(chess_lab_material_provider, wasm, "bundled:material-v2");
  if (name == "material-pst-v1")
    return provider(chess_lab_e1_provider, wasm, "bundled:material-pst-v1");
  throw EvaluationError("unknown bundled evaluator provider");
}
EvaluatorModule EvaluatorModule::native(const std::string &path) {
#ifdef __EMSCRIPTEN__
  (void)path;
  throw EvaluationError("native evaluator loading unavailable in WebAssembly");
#else
  auto s = std::make_shared<State>();
  // Use the identical resolved file for hashing and loading, even if the
  // caller supplies a basename that dlopen would otherwise search elsewhere.
  const auto artifact_path = std::filesystem::canonical(path).string();
  s->artifact = evaluator_artifact_sha256(artifact_path);
  s->provider = "native";
#ifdef _WIN32
  s->library = LoadLibraryA(artifact_path.c_str());
  require(s->library, "cannot load evaluator library");
  auto entry = reinterpret_cast<ChessEvalGetApiFn>(
      GetProcAddress(s->library, "chess_evaluator_get_api"));
#else
  s->library = dlopen(artifact_path.c_str(), RTLD_NOW | RTLD_LOCAL);
  require(s->library, "cannot load evaluator library");
  auto entry = reinterpret_cast<ChessEvalGetApiFn>(
      dlsym(s->library, "chess_evaluator_get_api"));
#endif
  s->negotiate(entry);
  if(s->artifact==IE_MATERIAL_SHA256) s->ie_kind=1;
  else if(s->artifact==IE_C1_SHA256) s->ie_kind=5;
  else if(s->artifact==IE_LPST_SHA256) s->ie_kind=6;
  return EvaluatorModule(s);
#endif
}
std::unique_ptr<Evaluator>
EvaluatorModule::create(const std::string &json) const {
  auto expected = resolve(state_->parameters, parse(json));
  auto p = std::make_unique<Evaluator::Impl>();
  p->module = state_;
  std::array<char, 4096> e{};
  auto status = state_->api.create_evaluator(json.data(), json.size(),
                                             &p->handle, e.data(), e.size());
  // Even a contract-violating provider that returns failure with a live handle
  // has that handle destroyed by Impl's guard before releasing the module.
  check(status, e);
  require(p->handle, "successful creation returned null handle");
  auto effective =
      fetch([&](char *o, uint64_t n, uint64_t *r, char *err, uint64_t en) {
        return state_->api.get_effective_configuration_json(p->handle, o, n, r,
                                                            err, en);
      });
  auto resolved = resolve(state_->parameters, effective);
  require(effective.size() == state_->parameters["properties"].size() &&
              canonical(effective) == canonical(resolved) &&
              canonical(effective) == canonical(expected),
          "effective configuration disagrees with requested values/defaults");
  auto &id = p->id;
  id.abi_major=state_->api.abi_major;
  id.abi_minor=state_->api.abi_minor;
  id.module_id = state_->metadata["module_id"];
  id.module_version = state_->metadata["module_version"];
  id.artifact_sha256 = state_->artifact;
  id.provider = state_->provider;
  id.canonical_configuration = canonical(effective);
#ifdef __EMSCRIPTEN__
  id.build = "wasm32;";
#else
  id.build = "native;pointer-bits=" + std::to_string(sizeof(void *) * 8) + ";";
#endif
#ifdef _MSC_VER
  id.build += "compiler=msvc-" + std::to_string(_MSC_FULL_VER);
#else
  id.build += std::string("compiler=") + __VERSION__;
#endif
#ifdef __linux__
  id.build += ";os=linux";
#elif defined(_WIN32)
  id.build += ";os=windows";
#elif defined(__APPLE__)
  id.build += ";os=apple";
#endif
#if defined(__x86_64__) || defined(_M_X64)
  id.build += ";arch=x86_64";
#elif defined(__aarch64__)
  id.build += ";arch=aarch64";
#endif
  id.build += ";engine=" CHESS_LAB_VERSION ";mode=" CHESS_LAB_BUILD_TYPE;
  Json identity = {{"module_id", id.module_id},
                   {"module_version", id.module_version},
                   {"effective", effective},
                   {"artifact_sha256", id.artifact_sha256},
                   {"provider", id.provider},
                   {"build", id.build},
                   {"abi_major", id.abi_major},
                   {"abi_minor", id.abi_minor},
                   {"snapshot_major", 1},
                   {"snapshot_minor", 0},
                   {"parameter_schema_version", 1}};
  id.fingerprint = digest(canonical(identity));
  return std::unique_ptr<Evaluator>(new Evaluator(std::move(p)));
}
Evaluator::Evaluator(std::unique_ptr<Impl> p) : impl_(std::move(p)) {}
Evaluator::~Evaluator() = default;
const EvaluationIdentity &Evaluator::identity() const noexcept {
  return impl_->id;
}
unsigned detail::incremental_evaluator_kind(const Evaluator &e) noexcept {
  return e.impl_->module->ie_kind;
}
bool Evaluator::usable() const {
  // Instantaneous health observation, not a lease or evaluation barrier.
  return impl_->usable.load(std::memory_order_acquire);
}
#ifdef CELAB_IE4E3_TEST_HOOK
namespace detail { thread_local void (*ie4e3_under_generic_lock_hook)()=nullptr; }
#endif
ChessEvalCentipawns Evaluator::evaluate(const ChessEvalPosition &p) {
  std::lock_guard lock(impl_->mutex);
  if (!impl_->usable)
    throw EvaluationError("evaluator quarantined until replacement");
  try {
#ifdef CELAB_IE4E3_TEST_HOOK
    if(detail::ie4e3_under_generic_lock_hook)detail::ie4e3_under_generic_lock_hook();
#endif
    require(validate(p) == 0, "invalid host snapshot");
    ChessEvalCentipawns score = INT32_MIN; // Detect success without writing output.
    std::array<char, 4096> e{};
    auto status = impl_->module->api.evaluate(impl_->handle, &p, &score,
                                              e.data(), e.size());
    check(status, e);
    require(score>=CHESS_EVAL_CP_MIN && score<=CHESS_EVAL_CP_MAX, "evaluator score outside centipawn range");
    return score;
  } catch (const std::exception &e) {
    impl_->usable = false;
    throw EvaluationError(e.what());
  }
}
void EvaluationSelection::replace(const EvaluatorModule &module,
                                  const std::string &json) {
  auto next = module.create(json);
  active_ = std::move(next);
  ++generation_;
}
Evaluator &EvaluationSelection::active() {
  if (!active_)
    throw EvaluationError("no evaluator selected");
  return *active_;
}

namespace detail {
#ifdef CELAB_IE4_CERTIFIED_SHA
namespace { constexpr bool verify = CELAB_IE4_VERIFY != 0; }
IE4Session::IE4Session(Evaluator& evaluator,bool native,std::span<const PieceCode,64> root):e(evaluator) {
  if(!native)return;
  auto &p=*e.impl_;const auto &id=p.id;
  if(id.provider!="native"||id.artifact_sha256!=CELAB_IE4_CERTIFIED_SHA||id.module_id!="org.chesslab.experimental.e3.nnueprobe"||id.module_version!="1.0.0"||id.canonical_configuration!="{}"||id.abi_major!=2||id.abi_minor!=0||id.snapshot_major!=1||id.snapshot_minor!=0)return;
  unsigned total=0;
  for(auto pc:root)total+=pc!=PieceCode::empty;
#if CELAB_IE4_VERIFY
  std::fprintf(stderr,"CELAB_IE4_DISPATCH pieces=%u threshold=13 enabled=%u\n",total,unsigned(total>=13 && total<=32));
  std::fflush(stderr);
#endif
  if(total<13 || total>32)return;
#ifndef __EMSCRIPTEN__
#ifdef _WIN32
  auto get=reinterpret_cast<IE4GetApi>(GetProcAddress(p.module->library,"celab_ie4_get_api"));
#else
  auto get=reinterpret_cast<IE4GetApi>(dlsym(p.module->library,"celab_ie4_get_api"));
#endif
  if(!get||get(6,&api,sizeof api)!=CHESS_EVAL_OK||!api.create||!api.destroy||!api.record||!api.eval||!api.eval_ready)throw EvaluationError("certified IE4 interface mismatch");
  state=api.create(verify?1:0);if(!state)throw EvaluationError("IE4 allocation failed");
#if CELAB_IE4_VERIFY
  std::fprintf(stderr,"CELAB_IE4_ACTIVE mode=verify\n");std::fflush(stderr);
#endif
#endif
}
IE4Session::~IE4Session(){if(state)api.destroy(state);}
#ifdef CELAB_IE4E1_TEST_HOOK
// Only in the separately compiled race-test executable, never timed.
thread_local void (*ie4e1_after_record_hook)()=nullptr;
#endif
void IE4Session::record(std::size_t ply,const IE4Dirty &d,const ChessEvalPosition *p){
  auto &impl=*e.impl_;
  // Certified module only; accumulator state is traversal-private.
  // Generic/snapshot evaluation and failure publication retain the mutex.
  if(!impl.usable.load(std::memory_order_acquire))throw EvaluationError("evaluator quarantined until replacement");
  if(!state || ply>=66 || (p && validate(*p)!=0) || api.record(state,static_cast<uint32_t>(ply),&d,p)!=CHESS_EVAL_OK){
    // Serialize failure publication with generic/snapshot scoring.
    std::lock_guard guard(impl.mutex);
    impl.usable.store(false,std::memory_order_release);
    throw EvaluationError("IE4 invalid eager child state");
  }
#ifdef CELAB_IE4E1_TEST_HOOK
  if(ie4e1_after_record_hook)ie4e1_after_record_hook();
#endif
  // Successful record linearizes here. Discard traversal on quarantine;
  // no private frame is published to any other traversal.
  if(!impl.usable.load(std::memory_order_acquire))throw EvaluationError("evaluator quarantined until replacement");
  eager_ready=true;
}
ChessEvalCentipawns IE4Session::evaluate(std::size_t ply,const ChessEvalPosition &p) {
  auto &impl=*e.impl_;std::lock_guard guard(impl.mutex);
  if(!impl.usable)throw EvaluationError("evaluator quarantined until replacement");
  try {
    require(ply<66 && validate(p)==0,"invalid IE4 host snapshot/ply");
    ChessEvalCentipawns score=INT32_MIN;std::array<char,4096> err{};
    check(api.eval(state,static_cast<uint32_t>(ply),&p,&score,err.data(),err.size()),err);
    require(score>=CHESS_EVAL_CP_MIN&&score<=CHESS_EVAL_CP_MAX,"IE4 score outside centipawn range");
    if(verify){ChessEvalCentipawns ref=INT32_MIN;err.fill(0);check(impl.module->api.evaluate(impl.handle,&p,&ref,err.data(),err.size()),err);require(ref==score,"IE4 full evaluation mismatch");}
    return score;
  }catch(const std::exception &error){impl.usable=false;throw EvaluationError(error.what());}
}

#ifdef CELAB_IE4E2_TEST_HOOK
thread_local void (*ie4e2_after_score_hook)()=nullptr;
#endif
ChessEvalCentipawns IE4Session::evaluate_ready(std::size_t ply,Side side,const ChessEvalPosition *p) {
  auto &impl=*e.impl_;
  if(!impl.usable.load(std::memory_order_acquire))throw EvaluationError("evaluator quarantined until replacement");
  ChessEvalCentipawns score=INT32_MIN;
  try {
    require(state && direct_ready() && ply>0 && ply<66 && (side==Side::white || side==Side::black),"invalid IE4 ready state/ply");
    const auto player=side==Side::white?0u:1u;
    require(bool(p)==verify && (!p || (validate(*p)==0 && p->side_to_move==player)),"invalid IE4 ready verification snapshot");
    std::array<char,4096> err{};
    check(api.eval_ready(state,static_cast<uint32_t>(ply),player,p,&score,err.data(),err.size()),err);
    require(score>=CHESS_EVAL_CP_MIN&&score<=CHESS_EVAL_CP_MAX,"IE4 ready score outside centipawn range");
    if(verify){
      // Generic ABI oracle retains the original serialization. Guard releases
      // before exception handling below reacquires it to publish failure.
      std::lock_guard guard(impl.mutex);
      require(impl.usable.load(std::memory_order_acquire),"evaluator quarantined until replacement");
      try {
        ChessEvalCentipawns ref=INT32_MIN;err.fill(0);
        check(impl.module->api.evaluate(impl.handle,p,&ref,err.data(),err.size()),err);
        require(ref==score,"IE4 ready full evaluation mismatch");
      }catch(const std::exception &){
        impl.usable.store(false,std::memory_order_release);
        throw;
      }
    }
  }catch(const std::exception &error){
    std::lock_guard guard(impl.mutex);
    impl.usable.store(false,std::memory_order_release);
    throw EvaluationError(error.what());
  }
#ifdef CELAB_IE4E2_TEST_HOOK
  if(ie4e2_after_score_hook)ie4e2_after_score_hook();
#endif
  // The final acquire is the success linearization point, not a promise
  // that quarantine cannot be published after this check and before return.
  if(!impl.usable.load(std::memory_order_acquire))throw EvaluationError("evaluator quarantined until replacement");
  return score;
}

#endif // CELAB_IE4_CERTIFIED_SHA
}

} // namespace chess_lab
