#pragma once
#include <stdio.h>
#include <regex>
#include <string>
#include <algorithm>
using std::regex_replace; using std::regex;
class SxSAssembly{
public:
	   std::wstring name=L"none";
       std::wstring culture=L"none";
       std::wstring type=L"none";
       std::wstring version = L"none";
       std::wstring publicKeyToken = L"none";
       std::wstring processorArchitecture = L"none";
       std::wstring versionScope = L"none";
	   bool winners=0;
	   std::wstring genname();
	   std::wstring genidentity();
};
class SxSPackage {
public:
	std::wstring name = L"none";
	std::wstring lang = L"";
	std::wstring version = L"none";
	std::wstring publicKeyToken = L"none";
	std::wstring processorArchitecture = L"";
	std::wstring genname();
	std::wstring genidentity();
};
uint64_t hash_data(std::wstring data, bool winners);
void ProcessHash(uint64_t &key,std::wstring attr ,std::wstring val,bool winners);
std::wstring generate_pseudo_key(SxSAssembly assembly);
std::wstring generate_sxs_name(SxSAssembly assembly);