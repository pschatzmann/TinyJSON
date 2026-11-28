// Reader: single-pass JSON reader that calls handlers registered by key path.
// The parser is a byte-driven state machine. All state lives in the Reader, so a
// Timeout can occur at any byte and resume() continues exactly where it stopped.
#ifndef TINYJSON_READER_H
#define TINYJSON_READER_H

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include "Array.h"
#include "Config.h"
#include "Convert.h"
#include "Input.h"
#include "Scanner.h"
#include "Types.h"

#if TinyJSON_ENABLE_ARDUINO && defined(ARDUINO)
#include <WString.h>
#endif
#if TinyJSON_ENABLE_STD_STRING
#include <string>
#endif
#if TinyJSON_ENABLE_STD_VECTOR
#include <vector>
#endif

namespace TinyJSON {

/// @brief Transient view of one value, valid only during a handler call.
/// Use as(), read() or string() to get the value, type() to see what it is.
class Value {
public:
    Value() : type_(Type::Null) {
        raw_.data = 0;
        raw_.size = 0;
    }

    Type type() const { return type_; }

    // Converts the value (decisions D6 to D8).
    template <typename T>
    Error read(T& out) const {
        return detail::readValue(type_, raw_, out);
    }

    template <typename T>
    bool as(T& out) const {
        return read(out) == Error::None;
    }

    // Raw bytes of a string (quotes excluded, escapes not decoded).
    StringView string() const {
        if (type_ == Type::String) return raw_;
        StringView none = {0, 0};
        return none;
    }

    // Decodes a string into buf (NUL-terminated).
    Status decode(char* buf, size_t cap) const {
        if (type_ != Type::String) return makeStatus(Error::TypeMismatch, 0);
        return detail::decodeString(raw_, buf, cap);
    }

    // Bytes needed for the decoded string, without terminator.
    size_t decodedSize() const {
        return type_ == Type::String ? detail::decodedLength(raw_) : 0;
    }

private:
    template <int> friend class BasicReader;
    Value(Type type, StringView raw) : type_(type), raw_(raw) {}

    Type type_;
    StringView raw_;
};

namespace detail {

// Calls a handler and turns its result into "continue" (true) or "abort" (false).
template <class R>
struct HandlerResult {
    template <class F, class A>
    static bool invoke(F& f, A a) { return f(a); }
    template <class F, class A, class B>
    static bool invoke(F& f, A a, B b) { return f(a, b); }
};

template <>
struct HandlerResult<void> {
    template <class F, class A>
    static bool invoke(F& f, A a) {
        f(a);
        return true;
    }
    template <class F, class A, class B>
    static bool invoke(F& f, A a, B b) {
        f(a, b);
        return true;
    }
};

enum SegKind { kSegKey = 0, kSegIndex = 1, kSegAny = 2 };

struct Seg {
    uint8_t kind;
    const char* name;  // kSegKey: name bytes (not terminated)
    uint8_t len;       // kSegKey: name length
    uint32_t index;    // kSegIndex: array index
};

const uint8_t kMaxSegName = 200;
const uint8_t kMaxSegments = 200;

// Parses one segment at p[i]; advances i. Returns false on syntax error.
inline bool parseSeg(const char* p, size_t& i, Seg& s, char sep) {
    if (p[i] == '[') {
        ++i;
        if (p[i] == ']') {
            ++i;
            s.kind = kSegAny;
            return true;
        }
        uint32_t n = 0;
        size_t digits = 0;
        while (isDigit(p[i])) {
            n = n * 10 + static_cast<uint32_t>(p[i] - '0');
            if (n > 65535) return false;
            ++i;
            ++digits;
        }
        if (digits == 0 || p[i] != ']') return false;
        ++i;
        s.kind = kSegIndex;
        s.index = n;
        return true;
    }
    size_t start = i;
    while (p[i] != 0 && p[i] != sep && p[i] != '[') ++i;
    size_t len = i - start;
    if (len == 0 || len > kMaxSegName) return false;
    s.kind = kSegKey;
    s.name = p + start;
    s.len = static_cast<uint8_t>(len);
    return true;
}

// Checks path syntax and counts segments. The empty path is the root (0 segments).
inline bool validatePath(const char* p, uint8_t& count, char sep) {
    count = 0;
    if (p == 0) return false;
    if (p[0] == 0) return true;
    size_t i = 0;
    Seg s;
    while (p[i] != 0) {
        if (count >= kMaxSegments) return false;
        if (!parseSeg(p, i, s, sep)) return false;
        ++count;
        if (p[i] == sep) {
            ++i;
            if (p[i] == 0 || p[i] == '[' || p[i] == sep) return false;
        } else if (p[i] != 0 && p[i] != '[') {
            return false;
        }
    }
    return true;
}

// Returns segment number r (0-based) of a validated path.
inline bool segAt(const char* p, uint8_t r, Seg& s, char sep) {
    size_t i = 0;
    for (uint8_t k = 0;; ++k) {
        if (p[i] == 0) return false;
        if (k > 0 && p[i] == sep) ++i;
        if (!parseSeg(p, i, s, sep)) return false;
        if (k == r) return true;
    }
}

// Text targets: clear and append decoded chunks. Specialised per supported type.
template <class S>
struct TextTarget;
#if TinyJSON_ENABLE_ARDUINO && defined(ARDUINO)
template <>
struct TextTarget<String> {
    static void clear(String& s) { s = ""; }
    static void append(String& s, StringView c) {
        for (size_t i = 0; i < c.size; ++i) s += c.data[i];
    }
};
#endif
#if TinyJSON_ENABLE_STD_STRING
template <>
struct TextTarget<std::string> {
    static void clear(std::string& s) { s.clear(); }
    static void append(std::string& s, StringView c) { s.append(c.data, c.size); }
};
#endif

// Typed targets. A type is a typed target when TypedTarget<T> defines Result.
typedef Error (*ValueFn)(void*, const Value&);
typedef Error (*ChunkFn)(void*, StringView, bool, bool);
typedef void (*ResetFn)(void*);

template <typename T>
Error bindValue(void* obj, const Value& v) {
    return v.read(*static_cast<T*>(obj));
}

template <typename S>
Error bindText(void* obj, StringView chunk, bool, bool first) {
    S& s = *static_cast<S*>(obj);
    if (first) TextTarget<S>::clear(s);
    TextTarget<S>::append(s, chunk);
    return Error::None;
}

template <typename T>
struct TypedTarget {};

#define TINYJSON_SCALAR_TARGET(T)                                              \
    template <>                                                                \
    struct TypedTarget<T> {                                                    \
        typedef Status Result;                                                 \
        static ValueFn value() { return &bindValue<T>; }                       \
        static ChunkFn chunk() { return 0; }                                   \
        static ResetFn reset() { return 0; }                                   \
        static bool text() { return false; }                                   \
    };

TINYJSON_SCALAR_TARGET(int)
TINYJSON_SCALAR_TARGET(long)
#if TinyJSON_ENABLE_FLOAT
TINYJSON_SCALAR_TARGET(float)
TINYJSON_SCALAR_TARGET(double)
#endif
#undef TINYJSON_SCALAR_TARGET

#if TinyJSON_ENABLE_ARDUINO && defined(ARDUINO)
template <>
struct TypedTarget<String> {
    typedef Status Result;
    static ValueFn value() { return 0; }
    static ChunkFn chunk() { return &bindText<String>; }
    static ResetFn reset() { return 0; }
    static bool text() { return true; }
};
#endif

#if TinyJSON_ENABLE_STD_STRING
template <>
struct TypedTarget<std::string> {
    typedef Status Result;
    static ValueFn value() { return 0; }
    static ChunkFn chunk() { return &bindText<std::string>; }
    static ResetFn reset() { return 0; }
    static bool text() { return true; }
};
#endif

// Array<E, A>: appends until full; a value beyond the capacity is BufferTooSmall.
template <typename E, typename A>
Error appendArray(void* obj, const Value& v) {
    Array<E, A>& values = *static_cast<Array<E, A>*>(obj);
    E item = E();
    Error e = v.read(item);
    if (e != Error::None) return e;
    return values.append(item) ? Error::None : Error::BufferTooSmall;
}

template <typename E, typename A>
void clearArray(void* obj) {
    static_cast<Array<E, A>*>(obj)->clear();
}

template <typename E, typename A>
struct TypedTarget<Array<E, A> > {
    typedef Status Result;
    static ValueFn value() { return &appendArray<E, A>; }
    static ChunkFn chunk() { return 0; }
    static ResetFn reset() { return &clearArray<E, A>; }
    static bool text() { return false; }
};

#if TinyJSON_ENABLE_STD_VECTOR
// Appends each matching value; the vector is cleared at the start of each parse.
template <typename E, typename A>
Error appendValue(void* obj, const Value& v) {
    std::vector<E, A>& values = *static_cast<std::vector<E, A>*>(obj);
    E item = E();
    Error e = v.read(item);
    if (e != Error::None) return e;
    values.push_back(item);
    return Error::None;
}

template <typename E, typename A>
void clearValues(void* obj) {
    static_cast<std::vector<E, A>*>(obj)->clear();
}

// std::vector<E, A>: A is any allocator (std::allocator by default).
template <typename E, typename A>
struct TypedTarget<std::vector<E, A> > {
    typedef Status Result;
    static ValueFn value() { return &appendValue<E, A>; }
    static ChunkFn chunk() { return 0; }
    static ResetFn reset() { return &clearValues<E, A>; }
    static bool text() { return false; }
};
#endif

inline bool samePath(const char* a, const char* b) {
    size_t i = 0;
    for (;; ++i) {
        if (a[i] != b[i]) return false;
        if (a[i] == 0) return true;
    }
}

}  // namespace detail

/// @brief Single-pass JSON reader. Register paths with on() (typed targets or handlers) and onString(),
/// then call parse(). Values are delivered as they are read; nothing is stored unless you ask for it.
/// Paths: `a.b` for members, `a[0]` for an index, `a[]` for any element, `""` for the root.
/// After Error::Timeout, call resume() to continue from the same byte.
// Single-pass reader with a nesting limit of MaxDepth (1..200). Storage scales with
// MaxDepth, so a deeper limit costs memory in every Reader of that type. Use
// Reader (MaxDepth = MaxDepth) or pick another depth: BasicReader<16>.
template <int MaxDepth = TinyJSON_MAX_DEPTH>
class BasicReader {
public:
    static_assert(MaxDepth >= 1 && MaxDepth <= 200, "MaxDepth must be between 1 and 200");

public:
    // The character that separates parent and child keys in paths. Starts as
    // TinyJSON_PATH_SEPARATOR. May be changed between parses: every registered path is
    // checked against the new separator, and the change is refused (keeping the old one)
    // if a path would become invalid. During a parse the call returns InvalidState.
    Status setPathSeparator(char sep) {
        if (running_) return makeStatus(Error::InvalidState, cur_.pos);
        if (sep == '[' || sep == ']' || sep == '\\' || sep == 0) {
            return makeStatus(Error::UnexpectedCharacter, 0);
        }
        uint8_t counts[TinyJSON_MAX_PATHS];
        for (uint8_t p = 0; p < count_; ++p) {
            if (!detail::validatePath(entries_[p].path, counts[p], sep)) {
                return makeStatus(Error::UnexpectedCharacter, 0);
            }
        }
        for (uint8_t p = 0; p < count_; ++p) entries_[p].nseg = counts[p];
        pathSeparator_ = sep;
        return makeStatus(Error::None, 0);
    }

    char pathSeparator() const { return pathSeparator_; }

    BasicReader() : count_(0), depth_(0), state_(kValue), started_(false), resumable_(false),
               running_(false), valueMask_(0), chunkMask_(0), keyMask_(0),
               fullMask_(0), valLen_(0), chunkLen_(0), tok_(kTokNone), tokDone_(false),
               tokIsKey_(false), tokRaw_(false), tokChunks_(false), tokType_(Type::Null),
               word_(0), phase_(0), wordIndex_(0), hexCount_(0), hexValue_(0), high_(0) {
        for (uint8_t i = 0; i < (MaxDepth + 7) / 8; ++i) kind_[i] = 0;
        pathSeparator_ = TinyJSON_PATH_SEPARATOR;
        failure_ = Error::None;
        stringTargetMask_ = 0;
        chunkFirst_ = false;
    }

    // Registers a handler for a value at `path`. The handler is stored by
    // reference: pass a named callable that outlives parse(). Handlers return
    // void or bool (false aborts the parse). Scalars and containers fire here;
    // whole strings are delivered only if they fit TinyJSON_MAX_VALUE_LENGTH.
    // Handlers: any callable taking a Value. The return type is SFINAE-checked,
    // so typed targets below do not compete with this overload.
    template <typename F>
    auto on(const char* path, F& handler) -> decltype(handler(*static_cast<const Value*>(0)), Status()) {
        return addPath(path, const_cast<void*>(static_cast<const void*>(&handler)),
                       &callValue<F>, 0, false, 0);
    }

    // Typed targets: float, double, int, long, String, std::string, std::vector<E>.
    // The value is converted and stored when the path matches; a conversion
    // error (TypeMismatch, OutOfRange) ends the parse.
    template <typename T>
    typename detail::TypedTarget<T>::Result on(const char* path, T& target) {
        return addPath(path, &target, detail::TypedTarget<T>::value(), detail::TypedTarget<T>::chunk(),
                       detail::TypedTarget<T>::text(), detail::TypedTarget<T>::reset());
    }

    template <typename F>
    Status onString(const char* path, F& handler) {
        return addPath(path, const_cast<void*>(static_cast<const void*>(&handler)),
                       0, &callChunk<F>, false, 0);
    }

    // Starts a new parse of an in-memory buffer.
    Status parse(const char* json, size_t length) {
        buffer_ = BufferSource(json, length);
        cur_.la = detail::kNoLookahead;   // a new buffer: nothing is pending from before
        return parse(buffer_);
    }

    // Starts a new parse of a source. Returns Ok, an error, or Timeout. A byte that the
    // previous parse of this source looked at but did not use is kept, so a stream of
    // documents continues without losing a byte.
    Status parse(Source& source) {
        reset();
        cur_.source = &source;
        cur_.pos = 0;
        started_ = true;
        running_ = true;
        Status s = run();
        running_ = false;
        return s;
    }

    // Continues after a Timeout, from the byte where the parser stopped.
    Status resume() {
        if (!started_ || !resumable_) return makeStatus(Error::InvalidState, cur_.pos);
        running_ = true;
        Status s = run();
        running_ = false;
        return s;
    }

    // Checks a complete buffer without calling any handler.
    static Status validate(const char* json, size_t length) {
        BasicReader reader;
        return reader.parse(json, length);
    }

private:
    typedef detail::ValueFn ValueCall;
    typedef detail::ChunkFn ChunkCall;
    typedef detail::ResetFn ResetCall;

    struct Entry {
        const char* path;
        void* obj;
        ValueCall valueCall;
        ChunkCall chunkCall;
        ResetCall resetCall;
        uint8_t nseg;
    };

    enum State { kValue, kObjFirst, kArrFirst, kKey, kColon, kAfterValue, kToken, kDone };
    enum TokKind { kTokNone, kTokString, kTokNumber, kTokWord };
    enum { kDead = 255, kFired = 254, kNoCand = 255 };

    template <typename F>
    static Error callValue(void* obj, const Value& v) {
        typedef decltype((*static_cast<F*>(obj))(v)) R;
        return detail::HandlerResult<R>::invoke(*static_cast<F*>(obj), v) ? Error::None : Error::Aborted;
    }

    template <typename F>
    static Error callChunk(void* obj, StringView chunk, bool last, bool) {
        typedef decltype((*static_cast<F*>(obj))(chunk, last)) R;
        return detail::HandlerResult<R>::invoke(*static_cast<F*>(obj), chunk, last) ? Error::None : Error::Aborted;
    }

    Status addPath(const char* path, void* obj, ValueCall vc, ChunkCall cc, bool text, ResetCall rc) {
        if (running_) return makeStatus(Error::InvalidState, 0);
        uint8_t n = 0;
        if (!detail::validatePath(path, n, pathSeparator_)) return makeStatus(Error::UnexpectedCharacter, 0);
        for (uint8_t p = 0; p < count_; ++p) {
            if (detail::samePath(entries_[p].path, path)) return makeStatus(Error::InvalidState, 0);
        }
        if (count_ >= TinyJSON_MAX_PATHS) return makeStatus(Error::BufferTooSmall, 0);
        Entry& e = entries_[count_];
        e.path = path;
        e.obj = obj;
        e.valueCall = vc;
        e.chunkCall = cc;
        e.resetCall = rc;
        e.nseg = n;
        if (vc) valueMask_ |= (1u << count_);
        if (cc) chunkMask_ |= (1u << count_);
        if (text) stringTargetMask_ |= (1u << count_);
        ++count_;
        return makeStatus(Error::None, 0);
    }

    void reset() {
        for (uint8_t p = 0; p < count_; ++p) {
            if (entries_[p].resetCall) entries_[p].resetCall(entries_[p].obj);
        }
        for (uint8_t p = 0; p < count_; ++p) {
            reach_[p][0] = 0;
            for (uint8_t d = 1; d <= MaxDepth; ++d) reach_[p][d] = kDead;
        }
        for (uint8_t d = 0; d <= MaxDepth; ++d) index_[d] = 0;
        for (uint8_t i = 0; i < (MaxDepth + 7) / 8; ++i) kind_[i] = 0;
        depth_ = 0;
        state_ = kValue;
        keyMask_ = 0;
        fullMask_ = 0;
        valLen_ = 0;
        chunkLen_ = 0;
        failure_ = Error::None;
        resumable_ = false;
        tok_ = kTokNone;
        tokDone_ = false;
    }

    bool kindIsObject(uint8_t level) const { return ((kind_[level / 8] >> (level % 8)) & 1u) != 0; }

    void setKind(uint8_t level, bool object) {
        uint8_t mask = static_cast<uint8_t>(1u << (level % 8));
        if (object) {
            kind_[level / 8] |= mask;
        } else {
            kind_[level / 8] &= static_cast<uint8_t>(~mask);
        }
    }

    // Suspends the parser. The state is kept; resume() continues from it.
    // The status for a handler or conversion failure.
    Status failStatus(size_t pos) const {
        return makeStatus(failure_ == Error::None ? Error::Aborted : failure_, pos);
    }

    Status suspend() {
        resumable_ = true;
        return makeStatus(Error::Timeout, cur_.pos);
    }

    // Computes which paths fully match the value that is about to be read, and
    // the state their children start in (for containers).
    void enterValue(bool container) {
        const uint8_t D = depth_;
        const bool inObject = (D > 0) && kindIsObject(static_cast<uint8_t>(D - 1));
        const uint16_t idx = index_[D];
        if (D > 0 && !inObject && index_[D] < 65535) ++index_[D];
        fullMask_ = 0;
        for (uint8_t p = 0; p < count_; ++p) {
            const Entry& e = entries_[p];
            const uint8_t r = reach_[p][D];
            uint8_t child = kDead;
            bool full = false;
            if (D == 0) {
                full = (e.nseg == 0);
                child = full ? kFired : 0;
            } else if (r != kDead && r != kFired) {
                detail::Seg s;
                if (detail::segAt(e.path, r, s, pathSeparator_)) {
                    bool hit = inObject
                                   ? (s.kind == detail::kSegKey && ((keyMask_ >> p) & 1u) != 0)
                                   : (s.kind == detail::kSegAny ||
                                      (s.kind == detail::kSegIndex && s.index == idx));
                    if (hit) {
                        if (r + 1 == e.nseg) {
                            full = true;
                        } else {
                            child = static_cast<uint8_t>(r + 1);
                        }
                    }
                }
            }
            if (full) {
                fullMask_ |= (1u << p);
                if (container) child = kFired;
            }
            if (container) reach_[p][D + 1] = child;
        }
    }

    // Closes the innermost container; returns false if a handler aborted.
    bool closeContainer(bool object) {
        const uint8_t child = depth_;
        uint32_t mask = 0;
        for (uint8_t p = 0; p < count_; ++p) {
            if (reach_[p][child] == kFired) mask |= (1u << p);
            reach_[p][child] = kDead;
        }
        --depth_;
        StringView none = {0, 0};
        return dispatch(object ? Type::ObjectEnd : Type::ArrayEnd, none, mask & valueMask_);
    }

    bool dispatch(Type type, StringView raw, uint32_t mask) {
        for (uint8_t p = 0; p < count_; ++p) {
            if (((mask >> p) & 1u) == 0) continue;
            const Entry& e = entries_[p];
            Value v(type, raw);
            Error err = e.valueCall(e.obj, v);
            if (err != Error::None) {
                failure_ = err;
                return false;
            }
        }
        return true;
    }

    bool flushChunk(bool last) {
        StringView chunk = {chunkBuf_, chunkLen_};
        for (uint8_t p = 0; p < count_; ++p) {
            if (((fullMask_ & chunkMask_) >> p) & 1u) {
                const Entry& e = entries_[p];
                Error err = e.chunkCall(e.obj, chunk, last, chunkFirst_);
                if (err != Error::None) {
                    failure_ = err;
                    return false;
                }
            }
        }
        chunkFirst_ = false;
        chunkLen_ = 0;
        return true;
    }

    void beginKey() {
        keyMask_ = 0;
        for (uint8_t p = 0; p < count_; ++p) {
            keyPos_[p] = kNoCand;
            const uint8_t r = reach_[p][depth_];
            if (r == kDead || r == kFired) continue;
            detail::Seg s;
            if (detail::segAt(entries_[p].path, r, s, pathSeparator_) && s.kind == detail::kSegKey) {
                keyPtr_[p] = s.name;
                keyLen_[p] = s.len;
                keyPos_[p] = 0;
            }
        }
    }

    void matchKeyByte(char b) {
        for (uint8_t p = 0; p < count_; ++p) {
            if (keyPos_[p] == kNoCand) continue;
            if (keyPos_[p] < keyLen_[p] && keyPtr_[p][keyPos_[p]] == b) {
                ++keyPos_[p];
            } else {
                keyPos_[p] = kNoCand;
            }
        }
    }

    void endKey() {
        for (uint8_t p = 0; p < count_; ++p) {
            if (keyPos_[p] != kNoCand && keyPos_[p] == keyLen_[p]) keyMask_ |= (1u << p);
        }
    }

    // Starts a token. The caller has set tokRaw_/tokChunks_ for values.
    void beginToken(TokKind kind, Type type, const char* word) {
        tok_ = kind;
        tokType_ = type;
        word_ = word;
        tokDone_ = false;
        chunkFirst_ = true;
        phase_ = 0;
        wordIndex_ = 0;
        hexCount_ = 0;
        hexValue_ = 0;
        high_ = 0;
        dec_ = detail::IncDecoder();
        utf8_ = detail::Utf8State();
        valLen_ = 0;
        chunkLen_ = 0;
    }

    // Passes one raw string or scalar byte to the active token's consumers.
    Status consumeByte(char raw) {
        if (tokRaw_) {
            if (valLen_ >= TinyJSON_MAX_VALUE_LENGTH) return makeStatus(Error::BufferTooSmall, cur_.pos);
            valBuf_[valLen_++] = raw;
        }
        if (tokIsKey_ || tokChunks_) {
            char out[4];
            size_t n = dec_.feed(raw, out);
            for (size_t i = 0; i < n; ++i) {
                if (tokIsKey_) {
                    matchKeyByte(out[i]);
                } else {
                    if (chunkLen_ == TinyJSON_CHUNK_LENGTH && !flushChunk(false)) {
                        return failStatus(cur_.pos);
                    }
                    chunkBuf_[chunkLen_++] = out[i];
                }
            }
        }
        return makeStatus(Error::None, cur_.pos);
    }

    // One string byte. Phases: 0 body, 1 after backslash, 2 hex digits of a
    // \u escape, 3 expecting the second \u of a surrogate pair, 4 expecting 'u',
    // 5 hex digits of the low surrogate.
    Status stepString(int ch) {
        const size_t p = cur_.pos;
        switch (phase_) {
            case 0: {
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (ch == '"') {
                    if (TinyJSON_STRICT_UTF8 && !utf8_.complete()) return makeStatus(Error::InvalidUtf8, p);
                    cur_.get();
                    tokDone_ = true;
                    return makeStatus(Error::None, cur_.pos);
                }
                if (ch < 0x20) return makeStatus(Error::UnexpectedCharacter, p);
                if (ch == '\\') {
                    if (TinyJSON_STRICT_UTF8 && !utf8_.complete()) return makeStatus(Error::InvalidUtf8, p);
                    cur_.get();
                    phase_ = 1;
                    return consumeByte('\\');
                }
                if (TinyJSON_STRICT_UTF8 && !utf8_.feed(static_cast<uint8_t>(ch))) {
                    return makeStatus(Error::InvalidUtf8, p);
                }
                cur_.get();
                return consumeByte(static_cast<char>(ch));
            }
            case 1: {
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                switch (ch) {
                    case '"': case '\\': case '/': case 'b': case 'f': case 'n': case 'r': case 't':
                        cur_.get();
                        phase_ = 0;
                        return consumeByte(static_cast<char>(ch));
                    case 'u':
                        cur_.get();
                        phase_ = 2;
                        hexCount_ = 0;
                        hexValue_ = 0;
                        return consumeByte('u');
                    default:
                        return makeStatus(Error::InvalidEscape, p);
                }
            }
            case 2:
            case 5: {
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                int hv = detail::hexValue(ch);
                if (hv < 0) return makeStatus(Error::InvalidUnicode, p);
                cur_.get();
                Status s = consumeByte(static_cast<char>(ch));
                if (!s.ok()) return s;
                hexValue_ = hexValue_ * 16 + static_cast<uint32_t>(hv);
                if (++hexCount_ < 4) return s;
                if (phase_ == 2) {
                    if (hexValue_ >= 0xD800 && hexValue_<= 0xDBFF) {
                        high_ = hexValue_;
                        phase_ = 3;
                    } else if (hexValue_ >= 0xDC00 && hexValue_ <= 0xDFFF) {
                        return makeStatus(Error::InvalidUnicode, p);
                    } else {
                        phase_ = 0;
                    }
                } else {
                    if (hexValue_ < 0xDC00 || hexValue_ > 0xDFFF) return makeStatus(Error::InvalidUnicode, p);
                    phase_ = 0;
                }
                return s;
            }
            case 3: {
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (ch != '\\') return makeStatus(Error::InvalidUnicode, p);
                cur_.get();
                phase_ = 4;
                return consumeByte('\\');
            }
            default: {  // 4
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (ch != 'u') return makeStatus(Error::InvalidUnicode, p);
                cur_.get();
                phase_ = 5;
                hexCount_ = 0;
                hexValue_ = 0;
                return consumeByte('u');
            }
        }
    }

    // One number byte, following the grammar -?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?
    // Phases: 0 start, 1 after '-', 2 integer digits, 3 after integer part,
    // 4 after '.', 5 fraction digits, 6 after 'e', 7 after exponent sign, 8 exponent digits.
    Status stepNumber(int ch) {
        const size_t p = cur_.pos;
        const bool digit = detail::isDigit(ch);
        switch (phase_) {
            case 0:
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (ch == '-') {
                    cur_.get();
                    phase_ = 1;
                    return consumeByte('-');
                }
                if (ch == '0') {
                    cur_.get();
                    phase_ = 3;
                    return consumeByte('0');
                }
                if (ch >= '1' && ch <= '9') {
                    cur_.get();
                    phase_ = 2;
                    return consumeByte(static_cast<char>(ch));
                }
                return makeStatus(Error::InvalidNumber, p);
            case 1:
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (ch == '0') {
                    cur_.get();
                    phase_ = 3;
                    return consumeByte('0');
                }
                if (ch >= '1' && ch <= '9') {
                    cur_.get();
                    phase_ = 2;
                    return consumeByte(static_cast<char>(ch));
                }
                return makeStatus(Error::InvalidNumber, p);
            case 2:
                if (digit) {
                    cur_.get();
                    return consumeByte(static_cast<char>(ch));
                }
                phase_ = 3;
                return makeStatus(Error::None, p);
            case 3:
                if (ch == '.') {
                    cur_.get();
                    phase_ = 4;
                    return consumeByte('.');
                }
                if (ch == 'e' || ch == 'E') {
                    cur_.get();
                    phase_ = 6;
                    return consumeByte(static_cast<char>(ch));
                }
                tokDone_ = true;
                return makeStatus(Error::None, p);
            case 4:
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (!digit) return makeStatus(Error::InvalidNumber, p);
                cur_.get();
                phase_ = 5;
                return consumeByte(static_cast<char>(ch));
            case 5:
                if (digit) {
                    cur_.get();
                    return consumeByte(static_cast<char>(ch));
                }
                if (ch == 'e' || ch == 'E') {
                    cur_.get();
                    phase_ = 6;
                    return consumeByte(static_cast<char>(ch));
                }
                tokDone_ = true;
                return makeStatus(Error::None, p);
            case 6:
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (ch == '+' || ch == '-') {
                    cur_.get();
                    phase_ = 7;
                    return consumeByte(static_cast<char>(ch));
                }
                if (digit) {
                    cur_.get();
                    phase_ = 8;
                    return consumeByte(static_cast<char>(ch));
                }
                return makeStatus(Error::InvalidNumber, p);
            case 7:
                if (ch < 0) return makeStatus(detail::eofError(ch), p);
                if (!digit) return makeStatus(Error::InvalidNumber, p);
                cur_.get();
                phase_ = 8;
                return consumeByte(static_cast<char>(ch));
            default:  // 8
                if (digit) {
                    cur_.get();
                    return consumeByte(static_cast<char>(ch));
                }
                tokDone_ = true;
                return makeStatus(Error::None, p);
        }
    }

    // One byte of true, false or null. The word completes without looking ahead.
    Status stepWord(int ch) {
        const size_t p = cur_.pos;
        if (ch < 0) return makeStatus(detail::eofError(ch), p);
        if (ch != word_[wordIndex_]) return makeStatus(Error::UnexpectedCharacter, p);
        cur_.get();
        ++wordIndex_;
        Status s = consumeByte(static_cast<char>(ch));
        if (word_[wordIndex_] == 0) tokDone_ = true;
        return s;
    }

    // Advances the active token by one byte (the peeked byte ch, not timed out).
    Status stepToken(int ch) {
        switch (tok_) {
            case kTokString: return stepString(ch);
            case kTokNumber: return stepNumber(ch);
            default: return stepWord(ch);
        }
    }

    // Runs the active token until it completes, an error occurs, or input is missing.
    Status runToken() {
        for (;;) {
            int ch = cur_.peek();
            if (ch == kTimeout) return suspend();
            Status s = stepToken(ch);
            if (!s.ok()) return s;
            if (tokDone_) return makeStatus(Error::None, cur_.pos);
        }
    }

    // Completes a token: delivers its value (or ends the key).
    bool finishToken() {
        if (tokIsKey_) {
            endKey();
            return true;
        }
        if (tokChunks_ && !flushChunk(true)) return false;
        uint32_t valueFull = fullMask_ & valueMask_;
        if (valueFull == 0) return true;
        StringView raw = {valBuf_, valLen_};
        return dispatch(tokType_, raw, valueFull);
    }

    Status run();

    Entry entries_[TinyJSON_MAX_PATHS];
    uint8_t count_;
    char pathSeparator_;
    uint8_t reach_[TinyJSON_MAX_PATHS][MaxDepth + 1u];
    uint16_t index_[MaxDepth + 1u];
    uint8_t kind_[(MaxDepth + 7u) / 8u];
    uint8_t depth_;
    State state_;
    bool started_;
    bool resumable_;
    Error failure_;
    uint32_t stringTargetMask_;
    bool chunkFirst_;
    bool running_;
    uint32_t valueMask_;
    uint32_t chunkMask_;
    uint32_t keyMask_;
    uint32_t fullMask_;
    const char* keyPtr_[TinyJSON_MAX_PATHS];
    uint8_t keyLen_[TinyJSON_MAX_PATHS];
    uint8_t keyPos_[TinyJSON_MAX_PATHS];
    detail::Cursor cur_;
    BufferSource buffer_;
    char valBuf_[TinyJSON_MAX_VALUE_LENGTH];
    size_t valLen_;
    char chunkBuf_[TinyJSON_CHUNK_LENGTH];
    size_t chunkLen_;
    // Active token.
    TokKind tok_;
    bool tokDone_;
    bool tokIsKey_;
    bool tokRaw_;
    bool tokChunks_;
    Type tokType_;
    const char* word_;
    uint8_t phase_;
    uint8_t wordIndex_;
    uint8_t hexCount_;
    uint32_t hexValue_;
    uint32_t high_;
    detail::IncDecoder dec_;
    detail::Utf8State utf8_;
};

// The parser loop. Each state is resumable: a Timeout leaves state_ and the
// token fields unchanged.
template <int MaxDepth>
inline Status BasicReader<MaxDepth>::run() {
    resumable_ = false;
    for (;;) {
        switch (state_) {
            case kDone:
                return makeStatus(Error::None, cur_.pos);

            case kAfterValue: {
                int ch = detail::skipWhitespace(cur_);
                if (ch == kTimeout) return suspend();
                if (depth_ == 0) {
                    if (ch >= 0) return makeStatus(Error::TrailingData, cur_.pos);
                    state_ = kDone;
                    break;
                }
                if (ch < 0) return makeStatus(detail::eofError(ch), cur_.pos);
                bool object = kindIsObject(static_cast<uint8_t>(depth_ - 1));
                if (ch == ',') {
                    cur_.get();
                    state_ = object ? kKey : kValue;
                    break;
                }
                if ((ch == '}' && object) || (ch == ']' && !object)) {
                    cur_.get();
                    if (!closeContainer(object)) return failStatus(cur_.pos);
                    break;
                }
                return makeStatus(Error::UnexpectedCharacter, cur_.pos);
            }

            case kObjFirst: {
                int ch = detail::skipWhitespace(cur_);
                if (ch == kTimeout) return suspend();
                state_ = (ch == '}') ? kAfterValue : kKey;
                break;
            }

            case kArrFirst: {
                int ch = detail::skipWhitespace(cur_);
                if (ch == kTimeout) return suspend();
                state_ = (ch == ']') ? kAfterValue : kValue;
                break;
            }

            case kKey: {
                int ch = detail::skipWhitespace(cur_);
                if (ch == kTimeout) return suspend();
                if (ch < 0) return makeStatus(detail::eofError(ch), cur_.pos);
                if (ch != '"') return makeStatus(Error::UnexpectedCharacter, cur_.pos);
                cur_.get();
                beginKey();
                tokIsKey_ = true;
                tokRaw_ = false;
                tokChunks_ = false;
                beginToken(kTokString, Type::String, 0);
                state_ = kToken;
                break;
            }

            case kColon: {
                int ch = detail::skipWhitespace(cur_);
                if (ch == kTimeout) return suspend();
                if (ch < 0) return makeStatus(detail::eofError(ch), cur_.pos);
                if (ch != ':') return makeStatus(Error::UnexpectedCharacter, cur_.pos);
                cur_.get();
                state_ = kValue;
                break;
            }

            case kValue: {
                int ch = detail::skipWhitespace(cur_);
                if (ch == kTimeout) return suspend();
                if (ch < 0) return makeStatus(detail::eofError(ch), cur_.pos);
                if (ch == ',' || ch == ']' || ch == '}') {
                    return makeStatus(Error::MissingValue, cur_.pos);
                }

                if (ch == '{' || ch == '[') {
                    if (depth_ >= MaxDepth) return makeStatus(Error::NestingTooDeep, cur_.pos);
                    bool object = (ch == '{');
                    size_t start = cur_.pos;
                    cur_.get();
                    enterValue(true);
                    if (fullMask_ & stringTargetMask_) return makeStatus(Error::TypeMismatch, start);
                    StringView none = {0, 0};
                    if (!dispatch(object ? Type::ObjectStart : Type::ArrayStart, none,
                                  fullMask_ & valueMask_)) {
                        return failStatus(start);
                    }
                    setKind(depth_, object);
                    if (!object) index_[depth_ + 1] = 0;
                    ++depth_;
                    state_ = object ? kObjFirst : kArrFirst;
                    break;
                }

                // Scalar: decide the token kind, then start it.
                enterValue(false);
                if (ch != '"' && (fullMask_ & stringTargetMask_)) return makeStatus(Error::TypeMismatch, cur_.pos);
                tokIsKey_ = false;
                if (ch == '"') {
                    tokRaw_ = (fullMask_ & valueMask_) != 0;
                    tokChunks_ = (fullMask_ & chunkMask_) != 0;
                    cur_.get();
                    beginToken(kTokString, Type::String, 0);
                } else if (ch == '-' || detail::isDigit(ch)) {
                    tokRaw_ = (fullMask_ & valueMask_) != 0;
                    tokChunks_ = false;
                    beginToken(kTokNumber, Type::Number, 0);
                } else if (ch == 't' || ch == 'f' || ch == 'n') {
                    tokRaw_ = (fullMask_ & valueMask_) != 0;
                    tokChunks_ = false;
                    if (ch == 't') {
                        beginToken(kTokWord, Type::Boolean, "true");
                    } else if (ch == 'f') {
                        beginToken(kTokWord, Type::Boolean, "false");
                    } else {
                        beginToken(kTokWord, Type::Null, "null");
                    }
                } else {
                    return makeStatus(Error::UnexpectedCharacter, cur_.pos);
                }
                state_ = kToken;
                break;
            }

            case kToken: {
                Status s = runToken();
                if (!s.ok()) return s;
                if (!finishToken()) return failStatus(cur_.pos);
                state_ = tokIsKey_ ? kColon : kAfterValue;
                break;
            }
        }
    }
}

// Default reader: nesting limited by TinyJSON_MAX_DEPTH.
typedef BasicReader<> Reader;

}  // namespace TinyJSON

#endif  // TINYJSON_READER_H
