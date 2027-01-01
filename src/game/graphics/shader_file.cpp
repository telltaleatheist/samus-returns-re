#include "game/graphics/shader_file.h"

#include <algorithm>
#include <cstring>
#include <optional>

namespace msr::game {
namespace {

// FIX (A): every read stays inside the file, and a list that leads back into itself ends.
class Bytes {
 public:
    explicit Bytes(const std::vector<uint8_t>& bytes) : bytes_(bytes) {}
    uint32_t word(size_t at) {
        uint32_t value = 0;
        if (at > bytes_.size() || bytes_.size() - at < 4)
            good_ = false;
        else
            std::memcpy(&value, &bytes_[at], 4);
        return value;
    }
    const char* text(size_t at) {
        if (at < bytes_.size() && std::memchr(&bytes_[at], 0, bytes_.size() - at))
            return reinterpret_cast<const char*>(&bytes_[at]);
        good_ = false;
        return "";
    }
    // A list's items: each link is an item and the next link.
    std::vector<uint32_t> list(uint32_t link) {
        std::vector<uint32_t> items;
        while (link != 0 && good_) {
            items.push_back(word(link));
            link = word(size_t{link} + 4);
            good_ = good_ && items.size() <= bytes_.size() / 8;
        }
        return items;
    }
    bool good() const { return good_; }

 private:
    const std::vector<uint8_t>& bytes_;
    bool good_ = true;
};

// The names a compiled vertex program lists, with their places.
class ProgramNames {
 public:
    ProgramNames(Bytes& bytes, uint32_t at) : bytes_(bytes) {
        const size_t first = size_t{at} + bytes.word(size_t{at} + 8);
        rows_ = first + bytes.word(first + 0x30);
        count_ = bytes.word(first + 0x34);
        texts_ = first + bytes.word(first + 0x38);
    }
    // @ 0x001FAE18. The first of that name decides, whatever its kind; what follows a dot isn't part of the name.
    ProgramNumber find(const char* name, bool input) {
        const size_t length = std::strlen(name);
        for (uint32_t i = 0; i < count_ && bytes_.good(); ++i) {
            const size_t row = rows_ + size_t{i} * 8;
            const char* text = bytes_.text(texts_ + bytes_.word(row));
            if (std::strncmp(text, name, length) != 0 || (text[length] != '\0' && text[length] != '.'))
                continue;
            const uint32_t places = bytes_.word(row + 4), place = places & 0xFF;
            const auto [kind, start] = kind_of(place);
            if (!input && (kind == 0 || kind == ProgramNumber::kInput))
                break;
            // An input whose name has another kind of place still counts as one.
            return {input ? uint8_t{ProgramNumber::kInput} : kind, static_cast<uint8_t>(place - start), static_cast<uint8_t>((places >> 16) - start), text};
        }
        return {};
    }

 private:
    static std::pair<uint8_t, uint8_t> kind_of(uint32_t place) {
        if (place < 0x10) return {uint8_t{ProgramNumber::kInput}, uint8_t{0}};
        if (place < 0x70) return {uint8_t{ProgramNumber::kRow}, uint8_t{0x10}};
        if (place < 0x78) return {uint8_t{ProgramNumber::kLoop}, uint8_t{0x70}};
        if (place < 0x88) return {uint8_t{ProgramNumber::kSwitch}, uint8_t{0x78}};
        return {};
    }
    Bytes& bytes_;
    size_t rows_, texts_;
    uint32_t count_;
};

// Ids above 0xE6 go on at 0x3E8.
uint32_t index_of(uint32_t id) { return id > 0xE6 ? id - 0x301 : id; }

}  // namespace

ShaderFile::~ShaderFile() {
    for (const auto& program : programs_)
        delete program->pixels.m_kept;
}

std::unique_ptr<ShaderFile> ShaderFile::read(const std::string& name, std::vector<uint8_t> bytes) {
    std::unique_ptr<ShaderFile> file(new ShaderFile);
    file->name_ = name;
    file->bytes_ = std::move(bytes);
    return file->read() ? std::move(file) : nullptr;
}

bool ShaderFile::read() {
    Bytes bytes(bytes_);
    const std::vector<uint32_t> programs = bytes.list(bytes.word(0x08)), choices = bytes.list(bytes.word(0x0C));
    const std::vector<uint32_t> numbers = bytes.list(bytes.word(0x18)), inputs = bytes.list(bytes.word(0x20));
    const uint32_t first = bytes.word(0x10);

    std::fill(indices_, indices_ + kIds, -1);
    for (uint32_t number : numbers) {
        const uint32_t index = index_of(bytes.word(size_t{number} + 4));
        if (index < kIds)   // FIX (A)
            indices_[index] = static_cast<int32_t>(count_);
        ++count_;
    }
    for (uint32_t at : programs) {
        auto program = std::make_unique<Program>();
        const size_t pixels = bytes.word(size_t{at} + 20), size = bytes.word(size_t{at} + 16);
        if (!bytes.good() || pixels > bytes_.size() || size > bytes_.size() - pixels || !read_pixel_settings(&bytes_[pixels], size, &program->pixels))
            return false;
        program->names = bytes.word(size_t{at} + 12);
        ProgramNames names(bytes, program->names);
        for (uint32_t number : numbers)
            program->numbers.push_back(names.find(bytes.text(bytes.word(number)), false));
        for (uint32_t input : inputs) {
            const uint32_t use = bytes.word(size_t{input} + 4);
            if (use < std::size(program->shader.m_inputs))   // FIX (A)
                program->shader.m_inputs[use] = names.find(bytes.text(bytes.word(input)), true);
        }
        program->shader.m_file = name_.c_str();
        program->made = {&program->shader, &program->pixels};
        if (at == first)
            first_choice_ = static_cast<uint32_t>(programs_.size());
        programs_.push_back(std::move(program));
    }
    for (uint32_t choice : choices) {
        const uint32_t mask = bytes.word(choice), value = bytes.word(size_t{choice} + 4), wanted = bytes.word(size_t{choice} + 8);
        const auto found = std::find(programs.begin(), programs.end(), wanted);
        choices_.push_back({mask, mask & value, static_cast<uint32_t>(found - programs.begin())});
    }
    return bytes.good();
}

const ProgramNumber* ShaderFile::number(uint32_t id, int program) const {
    const uint32_t which = program < 0 ? first_choice_ : static_cast<uint32_t>(program), index = index_of(id);
    if (which >= programs_.size() || index >= kIds || indices_[index] < 0)
        return nullptr;
    const ProgramNumber& found = programs_[which]->numbers[static_cast<size_t>(indices_[index])];
    return found.m_name ? &found : nullptr;
}

const ProgramNumber* ShaderFile::number(const char* name, int program) {
    const uint32_t which = program < 0 ? first_choice_ : static_cast<uint32_t>(program);
    if (which >= programs_.size()) return nullptr;
    const auto [at, fresh] = programs_[which]->by_name.try_emplace(name);
    if (fresh) {
        Bytes bytes(bytes_);
        at->second = ProgramNames(bytes, programs_[which]->names).find(at->first.c_str(), false);
    }
    return at->second.m_name ? &at->second : nullptr;
}

VertexProgram* ShaderFile::program(int which) {
    const uint32_t at = which < 0 ? first_choice_ : static_cast<uint32_t>(which);
    return at < programs_.size() ? &programs_[at]->made : nullptr;
}

uint32_t ShaderFile::program_for(uint32_t wants) const {
    for (const Choice& choice : choices_)
        if ((wants & choice.mask) == choice.value)
            return choice.program;
    return first_choice_;
}

}  // namespace msr::game
