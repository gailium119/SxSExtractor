#include "havesxs.h"

uint64_t hash_data(std::wstring data, bool winners) {
	uint32_t hashes[4] = { 0, 0, 0, 0 };
	transform(data.begin(), data.end(), data.begin(), ::tolower);

	for (size_t i = 0; i < data.length(); i++) {
		size_t j = i % 4;
		hashes[j] *= 0x1003F;
		hashes[j] += static_cast<uint32_t>(data[i]);
	}

	uint64_t hashed = 0;
	hashed += static_cast<uint64_t>(hashes[0]) * 0x1E5FFFFFD27ULL;
	hashed += static_cast<uint64_t>(hashes[1]) * 0xFFFFFFDC00000051ULL;
	hashed += static_cast<uint64_t>(hashes[2]) * 0x1FFFFFFF7ULL;
	hashed += static_cast<uint64_t>(hashes[3]);
	return hashed;
}
void ProcessHash(uint64_t& key, std::wstring attr, std::wstring val, bool winners) {
	if (winners == true) { if (attr.compare(L"version") == 0)return; }
	if (val.compare(L"none") == 0) return;
	//wprintf(L"attr=%s",attr.data());
	//wprintf(L" val=%s\n",val.data());
	uint64_t hash_attr = hash_data(attr, winners);
	uint64_t hash_val = hash_data(val, winners);

	uint64_t both_hashes = hash_val + static_cast<uint64_t>(hash_attr * 0x1FFFFFFF7);
	key = both_hashes + static_cast<uint64_t>(key * 0x1FFFFFFF7);
}

std::wstring generate_pseudo_key(SxSAssembly assembly) {
	uint64_t key = 0;
	ProcessHash(key, L"name", assembly.name, assembly.winners);
	ProcessHash(key, L"culture", assembly.culture, assembly.winners);
	ProcessHash(key, L"type", assembly.type, assembly.winners);
	ProcessHash(key, L"version", assembly.version, assembly.winners);
	ProcessHash(key, L"publicKeyToken", assembly.publicKeyToken, assembly.winners);
	ProcessHash(key, L"processorArchitecture", assembly.processorArchitecture, assembly.winners);
	ProcessHash(key, L"versionScope", assembly.versionScope, assembly.winners);
	key &= 0xFFFFFFFFFFFFFFFF;
	std::wstring ret;
	ret.resize(16);
	swprintf(&ret[0], 17, L"%016llx", key);
	return ret;
}

std::wstring generate_sxs_name(SxSAssembly assembly) {
	std::wstring pseudo_key = generate_pseudo_key(assembly);
	std::wstring sxs_name = L"";
	assembly.name = regex_replace(assembly.name, std::wregex(L"[^A-z0-9\\-\\._]"), L"");
	if (assembly.name.length() > 40) {
		assembly.name = assembly.name.substr(0, 19) + L".." + assembly.name.substr(assembly.name.length() - 19, assembly.name.length());
	}
	if (assembly.culture.length() > 8) {
		assembly.culture = assembly.culture.substr(0, 3) + L".." + assembly.culture.substr(assembly.culture.length() - 3, assembly.culture.length());
	}
	sxs_name += assembly.processorArchitecture;
	sxs_name += L"_";
	sxs_name += assembly.name;
	sxs_name += L"_";
	sxs_name += assembly.publicKeyToken;
	sxs_name += L"_";
	if (!assembly.winners) {
		sxs_name += assembly.version;
		sxs_name += L"_";
	}
	sxs_name += assembly.culture;
	sxs_name += L"_";
	sxs_name += pseudo_key;
	//wprintf(L"scope=%s\n",assembly.versionScope);
	transform(sxs_name.begin(), sxs_name.end(), sxs_name.begin(), ::tolower);

	return sxs_name;
}

// 把 "neutral" / "none" / "*" 归一化为空串（大小写无关）
static std::wstring normalizeField(const std::wstring& s) {
	if (_wcsicmp(s.c_str(), L"neutral") == 0 ||
		_wcsicmp(s.c_str(), L"none") == 0 ||
		_wcsicmp(s.c_str(), L"*") == 0)
		return L"";
	return s;
}

// 变参拼接：字段之间用逗号连接，每个字段先归一化
template <typename... Args>
static std::wstring joinIdentity(Args&&... args) {
	std::wstring result;
	bool first = true;
	auto append = [&](const std::wstring& s) {
		if (!first) result += L",";
		first = false;
		result += normalizeField(s);
		};
	(append(std::forward<Args>(args)), ...);   // C++17 折叠表达式
	return result;
}

std::wstring SxSPackage::genname() {
	return name + L"~" + publicKeyToken + L"~" + processorArchitecture + L"~" + lang + L"~" + version;
}

std::wstring SxSPackage::genidentity() {
	return joinIdentity(name, publicKeyToken, processorArchitecture, lang, version);
}

std::wstring SxSAssembly::genname() {
	return generate_sxs_name(*this);
}

std::wstring SxSAssembly::genidentity() {
	return joinIdentity(name, publicKeyToken, processorArchitecture, culture, type, version);
}
