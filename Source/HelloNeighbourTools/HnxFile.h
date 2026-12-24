// Reader for the HNX interchange files written by the decompiler's converter (ue4dec hnx): objects of the cooked
// game packages with their tagged properties, re-encoded against a name table and an object table. The tags are
// applied to engine objects through the engine's own tagged-property loader, so values are bit-exact.

#pragma once

struct FHnxStruct
{
	FString PropertyName;
	FString StructName;
	int32 ArrayIndex;
	TArray<uint8> Tags;
};

struct FHnxObject
{
	uint8 Kind;                   // 0 = existing object (by Path), 1 = object of a converted package
	FString ClassPath;
	FString Path;
	int32 Outer;
	FString Name;
	uint32 Flags;
	TArray<uint8> Tags;
	TArray<FHnxStruct> Structs;
	TArray<uint8> Native;

	UObject* Resolved;            // the engine object this entry stands for (created by a builder, or loaded)
	bool bTriedResolve;

	FHnxObject() : Kind(0), Outer(0), Flags(0), Resolved(nullptr), bTriedResolve(false) {}

	const FHnxStruct* FindStruct(const FString& Property, int32 ArrayIndex = 0) const
	{
		for (const FHnxStruct& S : Structs)
		{
			if (S.PropertyName == Property && S.ArrayIndex == ArrayIndex)
			{
				return &S;
			}
		}
		return nullptr;
	}
};

// One tagged property, as stored (for reading single values without an engine object)
struct FHnxTag
{
	FString Name;
	FString Type;
	FString StructName;           // StructProperty: struct; ArrayProperty: inner type; ByteProperty: enum
	int32 ArrayIndex;
	int32 Size;
	int32 Start;                  // offset of the tag in the tag buffer
	int32 ValueOffset;            // offset of the value in the tag buffer
	uint8 BoolVal;
};

class FHnxFile
{
public:
	TArray<FString> Names;
	TArray<FHnxObject> Objects;   // object index i (1-based) is Objects[i - 1]
	TArray<FString> Missing;      // references that could not be resolved

	bool Load(const FString& FileName);

	FHnxObject* Get(int32 Index) { return Index >= 1 && Index <= Objects.Num() ? &Objects[Index - 1] : nullptr; }
	int32 FindIndex(const FString& Path) const;
	FHnxObject* Find(const FString& Path) { return Get(FindIndex(Path)); }

	// Indices of the objects whose outer is the given object
	TArray<int32> Children(int32 OuterIndex) const;

	// Engine object for an entry: what a builder registered, else the existing object at its path
	UObject* Resolve(int32 Index);
	void SetResolved(int32 Index, UObject* Object) { if (FHnxObject* O = Get(Index)) { O->Resolved = Object; O->bTriedResolve = true; } }

	// Applies an object's tagged properties to Target (whose class must have the same property names)
	bool ApplyTags(int32 Index, UObject* Target);
	// Applies only the named tagged properties
	bool ApplyTags(int32 Index, UObject* Target, const TArray<FString>& Only);
	// Applies tagged struct data to a struct value
	bool ApplyStruct(const TArray<uint8>& Tags, UScriptStruct* Struct, void* Data);

	// Reading single tags
	FString NameAt(const TArray<uint8>& Bytes, int32 Offset) const;
	bool ParseTags(const TArray<uint8>& Bytes, int32 Start, int32 End, TArray<FHnxTag>& Out) const;
	const FHnxTag* FindTag(const TArray<FHnxTag>& Tags, const TCHAR* Name, int32 ArrayIndex = 0) const;
	int32 ObjectTag(int32 Index, const TCHAR* Name) const;          // object index of an object property (0 if absent)
	FString NameTag(int32 Index, const TCHAR* Name) const;          // value of a name property ("" if absent)
	// Elements of an array-of-structs property: [start, end) of each element's tags
	bool StructArrayElements(int32 Index, const TCHAR* Name, TArray<TPair<int32, int32>>& Out) const;
	int32 Int32At(const TArray<uint8>& Bytes, int32 Offset) const { return *(const int32*)(Bytes.GetData() + Offset); }

	// Property records (from the converter) of Blueprint variables
	struct FPropertyRecord
	{
		FString Kind;
		int32 ArrayDim;
		uint64 Flags;
		FString RepNotify;
		int32 Ref1;
		int32 Ref2;
	};
	bool PropertyRecord(int32 Index, FPropertyRecord& Out) const;
	// Generated class record: super class and the class's own properties in field order
	bool ClassRecord(int32 Index, int32& OutSuper, TArray<int32>& OutProperties) const;

	// Runs Body with an archive over an object's cooked native data (what its class serializes after the tagged
	// properties), read the way the engine loads it. Object references must be exports of the HNX's single package.
	// Returns false if the archive failed; OutRemaining is the number of bytes Body did not read.
	bool ReadNative(int32 Index, TFunctionRef<void(FArchive&)> Body, int32& OutRemaining);
};
