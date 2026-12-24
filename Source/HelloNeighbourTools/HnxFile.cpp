#include "HelloNeighbourTools.h"
#include "HnxFile.h"

DEFINE_LOG_CATEGORY_STATIC(LogHnx, Log, All);

namespace
{
	// Tagged-property reader: names and object references go through the HNX tables
	class FHnxTagReader : public FMemoryReader
	{
	public:
		FHnxTagReader(const TArray<uint8>& Bytes, FHnxFile& InFile)
			: FMemoryReader(Bytes, true)
			, File(InFile)
		{
			SetUE4Ver(VER_UE4_AUTOMATIC_VERSION);
			ArIsPersistent = true;
		}

		virtual FArchive& operator<<(FName& Name) override
		{
			int32 Index = 0, Number = 0;
			FArchive& Ar = *this;
			Ar << Index << Number;
			Name = File.Names.IsValidIndex(Index) ? FName(*File.Names[Index], Number) : NAME_None;
			return *this;
		}

		virtual FArchive& operator<<(UObject*& Object) override
		{
			int32 Index = 0;
			FArchive& Ar = *this;
			Ar << Index;
			Object = File.Resolve(Index);
			return *this;
		}

		virtual FArchive& operator<<(FLazyObjectPtr& LazyObjectPtr) override
		{
			FUniqueObjectGuid Guid;
			FArchive& Ar = *this;
			Ar << Guid;
			LazyObjectPtr = Guid;
			return *this;
		}

		virtual FArchive& operator<<(FAssetPtr& AssetPtr) override
		{
			FString Path;
			FArchive& Ar = *this;
			Ar << Path;
			AssetPtr = FStringAssetReference(Path);
			return *this;
		}

		virtual FArchive& operator<<(FStringAssetReference& Value) override
		{
			FString Path;
			FArchive& Ar = *this;
			Ar << Path;
			Value = FStringAssetReference(Path);
			return *this;
		}

		virtual FString GetArchiveName() const override { return TEXT("FHnxTagReader"); }

	private:
		FHnxFile& File;
	};

	FString ReadString(FArchive& Ar)
	{
		FString S;
		Ar << S;
		return S;
	}

	// Native-data reader: object references are the cooked package's export indices (the HNX object index of an
	// export of the first package), names are not expected
	class FHnxNativeReader : public FMemoryReader
	{
	public:
		FHnxNativeReader(const TArray<uint8>& Bytes, FHnxFile& InFile)
			: FMemoryReader(Bytes, true)
			, File(InFile)
			, bBadReference(false)
		{
			SetUE4Ver(VER_UE4_AUTOMATIC_VERSION);
			ArIsPersistent = true;
		}

		virtual FArchive& operator<<(FName& Name) override
		{
			int32 Index = 0, Number = 0;
			FArchive& Ar = *this;
			Ar << Index << Number;
			Name = NAME_None;
			bBadReference = true;
			return *this;
		}

		virtual FArchive& operator<<(UObject*& Object) override
		{
			int32 Index = 0;
			FArchive& Ar = *this;
			Ar << Index;
			if (Index < 0)
			{
				bBadReference = true;
				Object = nullptr;
			}
			else
			{
				Object = File.Resolve(Index);
				if (Index > 0 && !Object)
				{
					bBadReference = true;
				}
			}
			return *this;
		}

		virtual FString GetArchiveName() const override { return TEXT("FHnxNativeReader"); }

		FHnxFile& File;
		bool bBadReference;
	};
}

bool FHnxFile::ReadNative(int32 Index, TFunctionRef<void(FArchive&)> Body, int32& OutRemaining)
{
	FHnxObject* O = Get(Index);
	OutRemaining = 0;
	if (!O || O->Native.Num() == 0)
	{
		return false;
	}
	FHnxNativeReader Reader(O->Native, *this);
	Body(Reader);
	OutRemaining = (int32)(Reader.TotalSize() - Reader.Tell());
	if (Reader.IsError() || Reader.bBadReference)
	{
		UE_LOG(LogHnx, Error, TEXT("Reading the native data of %s failed"), *O->Path);
		return false;
	}
	return true;
}

bool FHnxFile::Load(const FString& FileName)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FileName))
	{
		UE_LOG(LogHnx, Error, TEXT("Cannot read %s"), *FileName);
		return false;
	}
	FMemoryReader Ar(Bytes);
	uint8 Magic[4];
	Ar.Serialize(Magic, 4);
	if (FMemory::Memcmp(Magic, "HNX1", 4) != 0)
	{
		UE_LOG(LogHnx, Error, TEXT("%s is not an HNX file"), *FileName);
		return false;
	}
	int32 NameCount = 0;
	Ar << NameCount;
	for (int32 i = 0; i < NameCount; i++)
	{
		Names.Add(ReadString(Ar));
	}
	int32 ObjectCount = 0;
	Ar << ObjectCount;
	Objects.SetNum(ObjectCount);
	for (int32 i = 0; i < ObjectCount; i++)
	{
		FHnxObject& O = Objects[i];
		Ar << O.Kind;
		O.ClassPath = ReadString(Ar);
		O.Path = ReadString(Ar);
		Ar << O.Outer;
		O.Name = ReadString(Ar);
		Ar << O.Flags;
		int32 Size = 0;
		Ar << Size;
		O.Tags.SetNumUninitialized(Size);
		Ar.Serialize(O.Tags.GetData(), Size);
		int32 StructCount = 0;
		Ar << StructCount;
		for (int32 s = 0; s < StructCount; s++)
		{
			FHnxStruct S;
			S.PropertyName = ReadString(Ar);
			S.StructName = ReadString(Ar);
			Ar << S.ArrayIndex;
			Ar << Size;
			S.Tags.SetNumUninitialized(Size);
			Ar.Serialize(S.Tags.GetData(), Size);
			O.Structs.Add(S);
		}
		Ar << Size;
		O.Native.SetNumUninitialized(Size);
		Ar.Serialize(O.Native.GetData(), Size);
	}
	if (Ar.IsError())
	{
		UE_LOG(LogHnx, Error, TEXT("%s is truncated"), *FileName);
		return false;
	}
	UE_LOG(LogHnx, Display, TEXT("Loaded %s: %d objects, %d names"), *FileName, Objects.Num(), Names.Num());
	return true;
}

int32 FHnxFile::FindIndex(const FString& Path) const
{
	for (int32 i = 0; i < Objects.Num(); i++)
	{
		if (Objects[i].Path == Path)
		{
			return i + 1;
		}
	}
	return 0;
}

TArray<int32> FHnxFile::Children(int32 OuterIndex) const
{
	TArray<int32> Result;
	for (int32 i = 0; i < Objects.Num(); i++)
	{
		if (Objects[i].Outer == OuterIndex && Objects[i].Kind == 1)
		{
			Result.Add(i + 1);
		}
	}
	return Result;
}

UObject* FHnxFile::Resolve(int32 Index)
{
	FHnxObject* O = Get(Index);
	if (!O)
	{
		return nullptr;
	}
	if (O->bTriedResolve)
	{
		return O->Resolved;
	}
	O->bTriedResolve = true;
	if (O->Kind == 0)
	{
		O->Resolved = StaticFindObject(UObject::StaticClass(), nullptr, *O->Path);
		if (!O->Resolved && (O->Path.StartsWith(TEXT("/Game/")) || O->Path.StartsWith(TEXT("/Engine/"))))
		{
			O->Resolved = StaticLoadObject(UObject::StaticClass(), nullptr, *O->Path, nullptr, LOAD_None, nullptr);
		}
		if (!O->Resolved && O->ClassPath != TEXT("/Script/CoreUObject.Package"))
		{
			Missing.AddUnique(O->Path);
			UE_LOG(LogHnx, Warning, TEXT("Unresolved reference %s"), *O->Path);
		}
	}
	else if (!O->Resolved)
	{
		// an object of a converted package that no builder recreated: look for it where it would live now
		O->Resolved = StaticFindObject(UObject::StaticClass(), nullptr, *O->Path);
		if (!O->Resolved)
		{
			Missing.AddUnique(O->Path);
			UE_LOG(LogHnx, Warning, TEXT("No object for %s"), *O->Path);
		}
	}
	return O->Resolved;
}

bool FHnxFile::ApplyTags(int32 Index, UObject* Target)
{
	FHnxObject* O = Get(Index);
	if (!O || !Target)
	{
		return false;
	}
	FHnxTagReader Reader(O->Tags, *this);
	UClass* Class = Target->GetClass();
	Class->SerializeTaggedProperties(Reader, (uint8*)Target, Class, nullptr);
	if (Reader.IsError())
	{
		UE_LOG(LogHnx, Error, TEXT("Reading the properties of %s failed"), *O->Path);
		return false;
	}
	return true;
}

bool FHnxFile::ApplyTags(int32 Index, UObject* Target, const TArray<FString>& Only)
{
	FHnxObject* O = Get(Index);
	const int32 NoneName = Names.IndexOfByKey(FString(TEXT("None")));
	if (!O || !Target || NoneName == INDEX_NONE)
	{
		return false;
	}
	TArray<FHnxTag> Tags;
	ParseTags(O->Tags, 0, O->Tags.Num(), Tags);
	TArray<uint8> Selected;
	for (const FHnxTag& T : Tags)
	{
		if (Only.Contains(T.Name))
		{
			Selected.Append(O->Tags.GetData() + T.Start, T.ValueOffset + T.Size - T.Start);
		}
	}
	const int32 Terminator[2] = { NoneName, 0 };
	Selected.Append((const uint8*)Terminator, sizeof(Terminator));
	FHnxTagReader Reader(Selected, *this);
	UClass* Class = Target->GetClass();
	Class->SerializeTaggedProperties(Reader, (uint8*)Target, Class, nullptr);
	if (Reader.IsError())
	{
		UE_LOG(LogHnx, Error, TEXT("Reading the properties of %s failed"), *O->Path);
		return false;
	}
	return true;
}

bool FHnxFile::ApplyStruct(const TArray<uint8>& Tags, UScriptStruct* Struct, void* Data)
{
	FHnxTagReader Reader(Tags, *this);
	Struct->SerializeTaggedProperties(Reader, (uint8*)Data, Struct, nullptr);
	return !Reader.IsError();
}

FString FHnxFile::NameAt(const TArray<uint8>& Bytes, int32 Offset) const
{
	const int32 Index = Int32At(Bytes, Offset);
	const int32 Number = Int32At(Bytes, Offset + 4);
	FString S = Names.IsValidIndex(Index) ? Names[Index] : FString(TEXT("None"));
	if (Number > 0)
	{
		S += FString::Printf(TEXT("_%d"), Number - 1);
	}
	return S;
}

bool FHnxFile::ParseTags(const TArray<uint8>& Bytes, int32 Start, int32 End, TArray<FHnxTag>& Out) const
{
	int32 Pos = Start;
	while (Pos + 8 <= End)
	{
		FHnxTag Tag;
		Tag.Start = Pos;
		Tag.Name = NameAt(Bytes, Pos);
		Pos += 8;
		if (Tag.Name == TEXT("None"))
		{
			return true;
		}
		Tag.Type = NameAt(Bytes, Pos);
		Pos += 8;
		Tag.Size = Int32At(Bytes, Pos);
		Tag.ArrayIndex = Int32At(Bytes, Pos + 4);
		Pos += 8;
		Tag.BoolVal = 0;
		if (Tag.Type == TEXT("StructProperty"))
		{
			Tag.StructName = NameAt(Bytes, Pos);
			Pos += 8 + 16;
		}
		else if (Tag.Type == TEXT("BoolProperty"))
		{
			Tag.BoolVal = Bytes[Pos];
			Pos += 1;
		}
		else if (Tag.Type == TEXT("ByteProperty") || Tag.Type == TEXT("ArrayProperty"))
		{
			Tag.StructName = NameAt(Bytes, Pos);
			Pos += 8;
		}
		Tag.ValueOffset = Pos;
		Pos += Tag.Size;
		if (Pos > End)
		{
			return false;
		}
		Out.Add(Tag);
	}
	return false;
}

const FHnxTag* FHnxFile::FindTag(const TArray<FHnxTag>& Tags, const TCHAR* Name, int32 ArrayIndex) const
{
	for (const FHnxTag& T : Tags)
	{
		if (T.Name == Name && T.ArrayIndex == ArrayIndex)
		{
			return &T;
		}
	}
	return nullptr;
}

int32 FHnxFile::ObjectTag(int32 Index, const TCHAR* Name) const
{
	if (Index < 1 || Index > Objects.Num())
	{
		return 0;
	}
	const FHnxObject& O = Objects[Index - 1];
	TArray<FHnxTag> Tags;
	ParseTags(O.Tags, 0, O.Tags.Num(), Tags);
	const FHnxTag* T = FindTag(Tags, Name);
	return T && T->Size == 4 ? Int32At(O.Tags, T->ValueOffset) : 0;
}

FString FHnxFile::NameTag(int32 Index, const TCHAR* Name) const
{
	if (Index < 1 || Index > Objects.Num())
	{
		return FString();
	}
	const FHnxObject& O = Objects[Index - 1];
	TArray<FHnxTag> Tags;
	ParseTags(O.Tags, 0, O.Tags.Num(), Tags);
	const FHnxTag* T = FindTag(Tags, Name);
	return T && T->Size == 8 ? NameAt(O.Tags, T->ValueOffset) : FString();
}

bool FHnxFile::StructArrayElements(int32 Index, const TCHAR* Name, TArray<TPair<int32, int32>>& Out) const
{
	if (Index < 1 || Index > Objects.Num())
	{
		return false;
	}
	const FHnxObject& O = Objects[Index - 1];
	TArray<FHnxTag> Tags;
	ParseTags(O.Tags, 0, O.Tags.Num(), Tags);
	const FHnxTag* T = FindTag(Tags, Name);
	if (!T || T->Type != TEXT("ArrayProperty"))
	{
		return false;
	}
	const int32 Count = Int32At(O.Tags, T->ValueOffset);
	int32 Pos = T->ValueOffset + 4;
	const int32 End = T->ValueOffset + T->Size;
	for (int32 i = 0; i < Count; i++)
	{
		// each element is a tag list ending with None; find where it ends
		int32 ElemStart = Pos;
		int32 P = Pos;
		while (P + 8 <= End)
		{
			const FString N = NameAt(O.Tags, P);
			if (N == TEXT("None"))
			{
				P += 8;
				break;
			}
			const FString Type = NameAt(O.Tags, P + 8);
			int32 Size = Int32At(O.Tags, P + 16);
			int32 Q = P + 24;
			if (Type == TEXT("StructProperty")) Q += 8 + 16;
			else if (Type == TEXT("BoolProperty")) Q += 1;
			else if (Type == TEXT("ByteProperty") || Type == TEXT("ArrayProperty")) Q += 8;
			P = Q + Size;
		}
		TPair<int32, int32> Range;
		Range.Key = ElemStart;
		Range.Value = P;
		Out.Add(Range);
		Pos = P;
	}
	return true;
}

bool FHnxFile::PropertyRecord(int32 Index, FPropertyRecord& Out) const
{
	if (Index < 1 || Index > Objects.Num())
	{
		return false;
	}
	const FHnxObject& O = Objects[Index - 1];
	if (O.Native.Num() < 8)
	{
		return false;
	}
	FMemoryReader Ar(O.Native);
	Ar << Out.Kind;
	Ar << Out.ArrayDim;
	Ar << Out.Flags;
	Ar << Out.RepNotify;
	Ar << Out.Ref1;
	Ar << Out.Ref2;
	return !Ar.IsError();
}

bool FHnxFile::ClassRecord(int32 Index, int32& OutSuper, TArray<int32>& OutProperties) const
{
	if (Index < 1 || Index > Objects.Num())
	{
		return false;
	}
	const FHnxObject& O = Objects[Index - 1];
	if (O.Native.Num() < 8)
	{
		return false;
	}
	FMemoryReader Ar(O.Native);
	int32 Count = 0;
	Ar << OutSuper;
	Ar << Count;
	for (int32 i = 0; i < Count; i++)
	{
		int32 P = 0;
		Ar << P;
		OutProperties.Add(P);
	}
	return !Ar.IsError();
}
