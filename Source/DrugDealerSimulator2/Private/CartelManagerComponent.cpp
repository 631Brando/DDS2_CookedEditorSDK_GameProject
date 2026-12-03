#include "CartelManagerComponent.h"
#include "Engine/DataTable.h"
#include "HideoutEquipmentData.h"
#include "PetAnimalConfig.h"
#include "PieOrdinaryCraft.h"
#include "ShopOfferData.h"
#if WITH_EDITOR
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"
#include "UObject/Stack.h"
#include "UObject/UnrealType.h"
#endif

namespace
{
const FName CraftingUnlockGroup(TEXT("CRAFTING"));
const FName CharacterUnlockGroup(TEXT("CHARACTER"));
const FName LocalBankCurrency(TEXT("LOCAL"));
// The cooked sale handler records status 2 before requesting the next order.
constexpr int32 CompletedClientOrderStatus = 2;

const FShopOfferData* FindPieShop(const UCartelManagerComponent& Cartel, FName ShopID)
{
    return PieOrdinaryCraft::IsEnabled(Cartel.GetOwner()) && Cartel.ShopDatabase && !ShopID.IsNone()
        && Cartel.ShopDatabase->GetRowStruct() == FShopOfferData::StaticStruct()
        ? Cartel.ShopDatabase->FindRow<FShopOfferData>(ShopID, TEXT("PIE shop"), false) : nullptr;
}

const FShopOfferItemConfig* FindPieShopOffer(const UCartelManagerComponent& Cartel, FName ShopID, FName OfferID)
{
    const FShopOfferData* Shop = FindPieShop(Cartel, ShopID);
    return Shop && Shop->ShopOffer && !OfferID.IsNone() &&
        Shop->ShopOffer->GetRowStruct() == FShopOfferItemConfig::StaticStruct()
        ? Shop->ShopOffer->FindRow<FShopOfferItemConfig>(OfferID, TEXT("PIE shop offer"), false) : nullptr;
}

bool IsFixedRegularOffer(const FShopOfferItemConfig& Offer)
{
    return Offer.ItemType == EShopItemOfferType::Regular && !Offer.ItemId.IsNone()
        && Offer.ItemPrice >= 0 && Offer.ItemDefaultStock >= 0
        && Offer.ItemMaxStockPerLevel.IsEmpty() && Offer.ItemMaxOrderPerLevel.IsEmpty();
}

TArray<FDrugMixListItem> MakeMixList(const TMap<FGuid, FMixProportions>& Mixes)
{
    TArray<FDrugMixListItem> Result;
    Result.Reserve(Mixes.Num());
    for (const auto& Entry : Mixes)
    {
        FDrugMixListItem& Item = Result.AddDefaulted_GetRef();
        Item.MixGuid = Entry.Key;
        Item.MixProportions = Entry.Value;
    }
    return Result;
}

bool IsValidCharacterSubstance(const FSubstanceContentsData& Substance)
{
    return (!Substance.SubstanceID.IsNone() || Substance.MixGuid.IsValid()) &&
        FMath::IsFinite(Substance.GramAmount) && Substance.GramAmount > 0.0f;
}

bool IsSameCharacterSubstance(const FSubstanceContentsData& A, const FSubstanceContentsData& B)
{
    return A.SubstanceID == B.SubstanceID && A.MixGuid == B.MixGuid;
}

bool SupportsPieSharedUnlock(FName Group, FName Element)
{
    return Group == CraftingUnlockGroup || Group == CharacterUnlockGroup ||
        (Group == TEXT("FEATURE") && (Element == TEXT("NEGOTIATIONS") || Element == TEXT("HID-STASH")));
}

#if WITH_EDITOR
bool IsSpecialClientDefaultOverride(const FCharacterConfig& Override)
{
    FCharacterConfig Defaults;
    // AddNewSpecialClient supplies the cooked Blueprint default of 3600 seconds.
    if (Override.AverageOrderInterval == 3600.0f)
    {
        Defaults.AverageOrderInterval = Override.AverageOrderInterval;
    }

    for (TFieldIterator<FProperty> Property(FCharacterConfig::StaticStruct()); Property; ++Property)
    {
        if (const FTextProperty* TextProperty = CastField<FTextProperty>(*Property))
        {
            if (TextProperty->GetPropertyValue_InContainer(&Override).IsEmpty())
            {
                continue;
            }
        }
        if (!Property->Identical_InContainer(&Override, &Defaults))
        {
            UE_LOG(LogTemp, Verbose, TEXT("PIE character: unsupported override field %s"), *Property->GetName());
            return false;
        }
    }
    return true;
}

void RefreshPieCraftingWidgets(AActor* Owner)
{
    UClass* CraftingWidgetClass = FindObject<UClass>(nullptr,
        TEXT("/Game/GUI/Player/BigTabs/FocusActionScreens/FAS_CraftingDefaultWidget.FAS_CraftingDefaultWidget_C"));
    if (!CraftingWidgetClass)
    {
        return;
    }

    TArray<UUserWidget*> Widgets;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Owner, Widgets, CraftingWidgetClass, false);
    static const FName StationPropertyName(TEXT("StationRef"));
    static const FName RefreshFunctionName(TEXT("RefreshRecipies"));
    for (UUserWidget* Widget : Widgets)
    {
        const APlayerController* Player = Widget->GetOwningPlayer();
        const auto* StationProperty = FindFProperty<FObjectPropertyBase>(Widget->GetClass(), StationPropertyName);
        const AActor* Station = StationProperty
            ? Cast<AActor>(StationProperty->GetObjectPropertyValue_InContainer(Widget)) : nullptr;
        UFunction* Refresh = Widget->FindFunction(RefreshFunctionName);
        if (Player && Player->IsLocalController() && Player->GetWorld() == Owner->GetWorld() &&
            IsValid(Station) && Station->GetWorld() == Owner->GetWorld() && Refresh && Refresh->ParmsSize == 0)
        {
            Widget->ProcessEvent(Refresh, nullptr);
        }
    }
}
#endif
}

UCartelManagerComponent::UCartelManagerComponent(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->EquipmentDatabase = NULL;
    this->ShopDatabase = NULL;
    this->CharacterDatabase = NULL;
}

void UCartelManagerComponent::RegisterComponentTickFunctions(bool bRegister)
{
    if (bRegister && PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        PrimaryComponentTick.bCanEverTick = true;
        PrimaryComponentTick.bStartWithTickEnabled = false;
    }
    Super::RegisterComponentTickFunctions(bRegister);
}

bool UCartelManagerComponent::UnlockNewCartelPet(FName PetID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || PetID.IsNone() || CartelPetGuids.Contains(PetID))
    {
        return false;
    }
    UDataTable* Table = LoadObject<UDataTable>(nullptr,
        TEXT("/Game/DataTables/Databases/PetAnimalDatabase.PetAnimalDatabase"));
    if (!Table || Table->GetRowStruct() != FPetAnimalConfig::StaticStruct() ||
        !Table->FindRow<FPetAnimalConfig>(PetID, TEXT("PIE cartel pet"), false))
    {
        return false;
    }
    const FGuid Guid = FGuid::NewGuid();
    FPetAnimalData Pet;
    Pet.PetID = PetID;
    Pet.PetGuid = Guid;
    CartelPetGuids.Add(PetID, Guid);
    CartelPets.Add(Guid, MoveTemp(Pet));
    PetDataChanged();
    return true;
}


void UCartelManagerComponent::UnlockElement(FName UnlockGroup, FName NewUnlockElement, const FString& SpecificPlayer) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) ||
        !SupportsPieSharedUnlock(UnlockGroup, NewUnlockElement) ||
        NewUnlockElement.IsNone() || !SpecificPlayer.IsEmpty())
    {
        return;
    }

#if WITH_EDITOR
    const bool bAlreadyShared = IsElementUnlocked(UnlockGroup, NewUnlockElement);
#endif
    UnlockGroupData.FindOrAdd(UnlockGroup).ListData.Add(NewUnlockElement, TEXT(""));
    // The cooked event forwards the shared unlock to the local controller.
    UnlockLocalElement(UnlockGroup, NewUnlockElement);
#if WITH_EDITOR
    if (UnlockGroup == CraftingUnlockGroup && !bAlreadyShared)
    {
        RefreshPieCraftingWidgets(GetOwner());
    }
#endif
}



void UCartelManagerComponent::SetShopReputationPoints(FName ShopID, float Amount) {
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    if (!Shop || Shop->ReputationLevels.IsEmpty() || !FMath::IsFinite(Amount))
    {
        return;
    }
    const int32 PreviousLevel = GetShopReputationLevel(ShopID);
    ShopReputationPoints.Add(ShopID, FMath::Clamp(Amount, 0.0f, GetShopMaxReputation(ShopID)));
    const int32 CurrentLevel = GetShopReputationLevel(ShopID);
    if (CurrentLevel != PreviousLevel)
    {
        ShopReputationLevelChange(ShopID, CurrentLevel, CurrentLevel - PreviousLevel);
    }
}

void UCartelManagerComponent::SetMainAccount(FGuid Guid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !Guid.IsValid() ||
        Guid == MainBankAccount || !BankAccounts.Contains(Guid))
    {
        return;
    }
    for (TPair<FGuid, FBankAccountData>& Entry : BankAccounts)
    {
        Entry.Value.IsMainAccount = Entry.Key == Guid;
    }
    MainBankAccount = Guid;
    BankMoneyChanged(GetMainAccountMoney());
}

void UCartelManagerComponent::SetClothPrivate(FGuid ClothGuid, const FString& PlayerID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !ClothesCollectionCartel.Contains(ClothGuid) ||
        ClothesPrivateAssigns.FindRef(ClothGuid) == PlayerID)
    {
        return;
    }
    if (PlayerID.IsEmpty())
    {
        ClothesPrivateAssigns.Remove(ClothGuid);
    }
    else
    {
        ClothesPrivateAssigns.Add(ClothGuid, PlayerID);
    }
    ClothCollectionChanged();
}

void UCartelManagerComponent::SetClientActive(FGuid ClientGuid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }
    if (FCartelClientData* Client = CartelClients.Find(ClientGuid); Client && Client->ClientTotalSales < 0)
    {
        Client->ClientTotalSales = 0;
    }
}

void UCartelManagerComponent::SetBankMoney(float CashAmount) {
    SetAccountMoney(MainBankAccount, CashAmount);
}

void UCartelManagerComponent::SetAccountMoney(FGuid AccountGuid, float CashAmount) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !FMath::IsFinite(CashAmount) || CashAmount < 0.0f)
    {
        return;
    }
    FBankAccountData* Account = BankAccounts.Find(AccountGuid);
    if (!Account || Account->AccountCashCurrency != LocalBankCurrency || Account->AccountCashTotal == CashAmount)
    {
        return;
    }
    Account->AccountCashTotal = CashAmount;
    if (AccountGuid == MainBankAccount)
    {
        BankMoneyChanged(CashAmount);
    }
}

void UCartelManagerComponent::SellCollectionEquipment(FName EquipmentID, int32 Quantity) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || Quantity <= 0 || !EquipmentDatabase ||
        EquipmentDatabase->GetRowStruct() != FHideoutEquipmentData::StaticStruct())
    {
        return;
    }
    const auto* Definition = EquipmentDatabase->FindRow<FHideoutEquipmentData>(EquipmentID, TEXT("PIE equipment resale"), false);
    int32* Available = EquipmentCollection.Find(EquipmentID);
    FBankAccountData* Account = BankAccounts.Find(MainBankAccount);
    if (!Definition || !Available || *Available <= 0 || !Account || Account->AccountCashCurrency != LocalBankCurrency ||
        !FMath::IsFinite(Definition->EquipmentSalePrice) || Definition->EquipmentSalePrice < 0.0f)
    {
        return;
    }
    const int32 Sold = FMath::Min(*Available, Quantity);
    const float NewBalance = Account->AccountCashTotal + Sold * Definition->EquipmentSalePrice;
    if (!FMath::IsFinite(NewBalance))
    {
        return;
    }
    *Available -= Sold;
    if (*Available == 0)
    {
        EquipmentCollection.Remove(EquipmentID);
    }
    Account->AccountCashTotal = NewBalance;
    BankMoneyChanged(NewBalance);
    EquipmentCollectionChanged();
}

void UCartelManagerComponent::ResupplyEquipmentOffer(FName ShopID) {
}

void UCartelManagerComponent::RestockAllShops(int32 CurDayNum) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !ShopDatabase || CurDayNum < 1)
    {
        return;
    }
    for (FName ShopID : ShopDatabase->GetRowNames())
    {
        const FShopOfferData* Shop = FindPieShop(*this, ShopID);
        if (!Shop || !Shop->ShopOffer || Shop->ShopRestockInterval <= 0)
        {
            continue;
        }
        int32& Last = ShopLastRestock.FindOrAdd(ShopID, CurDayNum);
        const int64 Cycles = (static_cast<int64>(CurDayNum) - Last) / Shop->ShopRestockInterval;
        if (Cycles <= 0)
        {
            continue;
        }
        const int64 Days = Cycles * Shop->ShopRestockInterval;
        Last = static_cast<int32>(Last + Days);
        ResetShopBuyLimit(ShopID);

        FShopStockData* Stock = ShopStockUses.Find(ShopID);
        if (!Stock)
        {
            continue;
        }
        for (auto Entry = Stock->StockUsed.CreateIterator(); Entry; ++Entry)
        {
            const FShopOfferItemConfig* Offer = FindPieShopOffer(*this, ShopID, Entry.Key());
            if (!Offer || !IsFixedRegularOffer(*Offer) || Offer->ItemRestockPerDay <= 0)
            {
                continue;
            }
            const int64 Remaining = static_cast<int64>(Entry.Value()) - Days * Offer->ItemRestockPerDay;
            if (Remaining > 0)
            {
                Entry.Value() = static_cast<int32>(Remaining);
            }
            else
            {
                Entry.RemoveCurrent();
            }
        }
    }
}

void UCartelManagerComponent::ResetShopStock(FName ShopID) {
    if (FindPieShop(*this, ShopID))
    {
        ShopStockUses.Remove(ShopID);
    }
}

void UCartelManagerComponent::ResetShopBuyLimit(FName ShopID) {
    if (FindPieShop(*this, ShopID))
    {
        ShopCurBuyAmount.Remove(ShopID);
    }
}

void UCartelManagerComponent::ResetAllShopStocks() {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        ShopStockUses.Reset();
    }
}

void UCartelManagerComponent::ResetAllShopsBuyLimit() {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        ShopCurBuyAmount.Reset();
    }
}

void UCartelManagerComponent::RemoveShopStockItem(FName ShopID, FName OfferId, int32 Quantity) {
    if (Quantity <= 0 || GetShopOfferStock(ShopID, OfferId) < Quantity)
    {
        return;
    }

    int32& Used = ShopStockUses.FindOrAdd(ShopID).StockUsed.FindOrAdd(OfferId);
    Used = FMath::Max(Used, 0) + Quantity;
    ShopItemsObtained(ShopID, OfferId, Quantity);
}

void UCartelManagerComponent::RemoveMix(FGuid MixGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && MixGuid.IsValid())
    {
        const int32 Removed = DrugMixDatabase.Remove(MixGuid) + DrugMixArchive.Remove(MixGuid);
        if (Removed > 0)
        {
            DrugMixRemoved(MixGuid);
        }
    }
}

void UCartelManagerComponent::RemoveEquipmentFromOffer(FName EquipmentID, FName ShopID, int32 Quantity) {
}

void UCartelManagerComponent::RemoveEquipmentFromCollection(FName EquipmentID, int32 Quantity) {
    int32* Stock = PieOrdinaryCraft::IsEnabled(GetOwner()) ? EquipmentCollection.Find(EquipmentID) : nullptr;
    if (!Stock || Quantity <= 0 || *Stock < Quantity)
    {
        return;
    }

    *Stock -= Quantity;
    if (*Stock == 0)
    {
        EquipmentCollection.Remove(EquipmentID);
    }
    EquipmentCollectionChanged();
}

void UCartelManagerComponent::RemoveClothFromCollection(FGuid ListGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && ClothesCollectionCartel.Remove(ListGuid) > 0)
    {
        ClothesPrivateAssigns.Remove(ListGuid);
        ClothCollectionChanged();
    }
}

void UCartelManagerComponent::RemoveCharacterTerrainSpot(FGuid CharacterGuid) {
    AssignCharacterTerrainSpot(CharacterGuid, FGuid());
}

void UCartelManagerComponent::RemoveCharacterMaster(FGuid SlaveGuid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }

    FCartelCharacterData* Slave = CartelCharacters.Find(SlaveGuid);
    if (!Slave || !Slave->CharacterAssignedMaster.IsValid())
    {
        return;
    }

    const FGuid MasterGuid = Slave->CharacterAssignedMaster;
    Slave->CharacterAssignedMaster.Invalidate();
    if (FCartelCharacterData* Master = CartelCharacters.Find(MasterGuid))
    {
        Master->CharacterAssignedSlaves.Remove(SlaveGuid);
    }
}

void UCartelManagerComponent::RemoveCartelCharacter(FGuid CharacterGuid) {
    const FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (!Character || !Character->CharacterPlayerNetID.IsEmpty())
    {
        return;
    }
    RemoveCharacterMaster(CharacterGuid);
    ClearCharacterSlaves(CharacterGuid);
    CartelClientOrders.Remove(CharacterGuid);
    CartelClients.Remove(CharacterGuid);
    CartelCharacterStats.Remove(CharacterGuid);
    CartelCharacters.Remove(CharacterGuid);
    CharacterRemoved(CharacterGuid);
}

void UCartelManagerComponent::RemoveBankMoney(float CashAmount) {
    RemoveAccountMoney(MainBankAccount, CashAmount);
}

void UCartelManagerComponent::RemoveAccountMoney(FGuid AccountGuid, float CashAmount) {
    const FBankAccountData* Account = BankAccounts.Find(AccountGuid);
    if (Account && FMath::IsFinite(CashAmount) && CashAmount > 0.0f && CashAmount <= Account->AccountCashTotal)
    {
        SetAccountMoney(AccountGuid, Account->AccountCashTotal - CashAmount);
    }
}

void UCartelManagerComponent::RegisterShopEarnings(FName ShopID, int32 Earnings, bool FromBuy, float AddBonus) {
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    if (!Shop || Earnings < 0 || !FMath::IsFinite(AddBonus))
    {
        return;
    }
    const float Rate = FromBuy ? Shop->ReputationGainPerMoneyUnit : Shop->ReputationGainPerMoneyUnitSale;
    AddShopReputationPoints(ShopID, Earnings * Rate + AddBonus);
}

void UCartelManagerComponent::RegisterCharactarStats(FGuid CharacterGuid, FCharacterStatData InitStats) {
    if (CharacterExists(CharacterGuid) && !CartelCharacterStats.Contains(CharacterGuid) &&
        InitStats.SalesTotal >= 0 && InitStats.SaleGrams >= 0 && FMath::IsFinite(InitStats.Reputation))
    {
        CartelCharacterStats.Add(CharacterGuid, InitStats);
    }
}

void UCartelManagerComponent::RegisterBankAccount(FText AccountName, FName Currency, FBankAccountData& RegisteredAccount) {
    RegisteredAccount = FBankAccountData{};
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || Currency != LocalBankCurrency || AccountName.IsEmptyOrWhitespace())
    {
        return;
    }
    FBankAccountData Account;
    Account.AccountGuid = FGuid::NewGuid();
    Account.AccountName = MoveTemp(AccountName);
    Account.AccountCashCurrency = Currency;
    const FGuid Guid = Account.AccountGuid;
    const bool bFirst = !BankAccounts.Contains(MainBankAccount);
    Account.IsMainAccount = bFirst;
    BankAccounts.Add(Guid, Account);
    RegisteredAccount = Account;
    if (bFirst)
    {
        for (TPair<FGuid, FBankAccountData>& Entry : BankAccounts)
        {
            Entry.Value.IsMainAccount = Entry.Key == Guid;
        }
        MainBankAccount = Guid;
        BankMoneyChanged(0.0f);
    }
}


void UCartelManagerComponent::OverrideMixSettings(FGuid MixGuid, FMixProportions MixProportions) {
    FMixProportions* Current = PieOrdinaryCraft::IsEnabled(GetOwner()) ? DrugMixDatabase.Find(MixGuid) : nullptr;
    if (Current && !MixProportions.MixCustomName.IsEmptyOrWhitespace())
    {
        // Metadata edits keep the composition tied to existing stock and packages.
        Current->MixCustomName = MoveTemp(MixProportions.MixCustomName);
        Current->MixColorCode = MixProportions.MixColorCode;
    }
}

void UCartelManagerComponent::OutputDeadDropPackage(FDeadDropPackageData PackageData) {
    if (CharacterExists(PackageData.DealerGuid))
    {
        for (const FSubstanceContentsData& Entry : PackageData.PackageContents)
        {
            CharacterGiveSubstance(PackageData.DealerGuid, Entry);
        }
    }
}


void UCartelManagerComponent::KillCartelCharacter(FGuid CharacterGuid) {
    FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (Character && Character->CharacterPlayerNetID.IsEmpty() && !Character->CharacterOD)
    {
        Character->CharacterOD = true;
        CharacterDataChanged(CharacterGuid);
    }
}

bool UCartelManagerComponent::IsElementUnlockedForPlayer(FName UnlockGroup, FName NewUnlockElement, const FString& PlayerID) {
    // This PIE path only implements grants shared by the entire cartel.
    return IsElementUnlocked(UnlockGroup, NewUnlockElement);
}

bool UCartelManagerComponent::IsElementUnlocked(FName UnlockGroup, FName NewUnlockElement) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) ||
        !SupportsPieSharedUnlock(UnlockGroup, NewUnlockElement) || NewUnlockElement.IsNone())
    {
        return false;
    }

    const FUnlockGroupData* Group = UnlockGroupData.Find(UnlockGroup);
    const FString* Grant = Group ? Group->ListData.Find(NewUnlockElement) : nullptr;
    return Grant && Grant->IsEmpty();
}

bool UCartelManagerComponent::HasBankMoney(float CashAmount) {
    return PieOrdinaryCraft::IsEnabled(GetOwner()) && BankAccounts.Contains(MainBankAccount) &&
        FMath::IsFinite(CashAmount) && CashAmount >= 0.0f && GetMainAccountMoney() >= CashAmount;
}

float UCartelManagerComponent::GetShopReputationPoints(FName ShopID) {
    return FindPieShop(*this, ShopID) ? ShopReputationPoints.FindRef(ShopID) : 0.0f;
}

int32 UCartelManagerComponent::GetShopReputationLevel(FName ShopID) {
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    if (Shop)
    {
        const float Points = ShopReputationPoints.FindRef(ShopID);
        for (int32 Level = Shop->ReputationLevels.Num() - 1; Level > 0; --Level)
        {
            if (Points >= Shop->ReputationLevels[Level].LevelPointPool)
            {
                return Level;
            }
        }
    }
    return 0;
}

int32 UCartelManagerComponent::GetShopOfferStock(FName ShopID, FName OfferId) {
    const FShopOfferItemConfig* Offer = FindPieShopOffer(*this, ShopID, OfferId);
    if (!Offer || !IsFixedRegularOffer(*Offer))
    {
        return 0;
    }

    const FShopStockData* ShopStock = ShopStockUses.Find(ShopID);
    const int32 Used = ShopStock ? ShopStock->StockUsed.FindRef(OfferId) : 0;
    return FMath::Max(Offer->ItemDefaultStock - FMath::Max(Used, 0), 0);
}

void UCartelManagerComponent::GetShopOfferSpecial(FName ShopID, TArray<FShopOfferListItem>& OutList) {
}

void UCartelManagerComponent::GetShopOfferRotary(FName ShopID, TArray<FShopOfferListItem>& OutList) {
}

void UCartelManagerComponent::GetShopOfferRegular(FName ShopID, TArray<FShopOfferListItem>& OutList) {
    OutList.Reset();
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    if (!Shop || !Shop->ShopOffer || !Shop->PriceDiscountPerLevel.IsEmpty()
        || Shop->ShopOffer->GetRowStruct() != FShopOfferItemConfig::StaticStruct())
    {
        return;
    }

    const TArray<FName> OfferIDs = Shop->ShopOffer->GetRowNames();
    for (const FName OfferID : OfferIDs)
    {
        const auto* Offer = Shop->ShopOffer->FindRow<FShopOfferItemConfig>(OfferID, TEXT("PIE regular shop"), false);
        if (Offer && IsFixedRegularOffer(*Offer))
        {
            FShopOfferListItem& Item = OutList.AddDefaulted_GetRef();
            Item.ItemId = Offer->ItemId;
            Item.ItemCurPrice = Offer->ItemPrice;
            Item.ItemCurStock = GetShopOfferStock(ShopID, OfferID);
        }
    }
}

FShopOfferItemConfig UCartelManagerComponent::GetShopOfferConfig(FName ShopID, FName OfferId) {
    const FShopOfferItemConfig* Offer = FindPieShopOffer(*this, ShopID, OfferId);
    return Offer ? *Offer : FShopOfferItemConfig{};
}

float UCartelManagerComponent::GetShopMaxReputation(FName ShopID) {
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    return Shop && !Shop->ReputationLevels.IsEmpty() ? FMath::Max(Shop->ReputationLevels.Last().LevelPointPool, 0.0f) : 0.0f;
}

FPetAnimalData UCartelManagerComponent::GetPetData(FGuid PetGuid) {
    return PieOrdinaryCraft::IsEnabled(GetOwner()) && PetGuid.IsValid() ? CartelPets.FindRef(PetGuid) : FPetAnimalData{};
}

int32 UCartelManagerComponent::GetNextRestockDay(FName ShopID) {
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    const int32* Last = Shop ? ShopLastRestock.Find(ShopID) : nullptr;
    return Last && Shop->ShopRestockInterval > 0
        ? static_cast<int32>(FMath::Min<int64>(static_cast<int64>(*Last) + Shop->ShopRestockInterval, MAX_int32)) : 0;
}

EMixStatus UCartelManagerComponent::GetMixStatus(FGuid MixGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && MixGuid.IsValid())
    {
        if (DrugMixDatabase.Contains(MixGuid))
        {
            return EMixStatus::MixFound;
        }
        if (DrugMixArchive.Contains(MixGuid))
        {
            return EMixStatus::MixArchived;
        }
    }
    return EMixStatus::DoesNotExist;
}

FMixProportions UCartelManagerComponent::GetMixContents(FGuid MixGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && MixGuid.IsValid())
    {
        if (const FMixProportions* Active = DrugMixDatabase.Find(MixGuid))
        {
            return *Active;
        }
        if (const FMixProportions* Archived = DrugMixArchive.Find(MixGuid))
        {
            return *Archived;
        }
    }
    return FMixProportions{};
}

float UCartelManagerComponent::GetMainAccountMoney() {
    return GetAccountData(MainBankAccount).AccountCashTotal;
}

int32 UCartelManagerComponent::GetEquipmentPrice(FName EquipmentID, FName ShopID) {
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    const FShopOfferItemConfig* Offer = FindPieShopOffer(*this, ShopID, EquipmentID);
    return Shop && Shop->ShopType == EShopType::EquipmentShop && Shop->PriceDiscountPerLevel.IsEmpty()
        && Offer && IsFixedRegularOffer(*Offer) && Offer->ItemId == EquipmentID ? Offer->ItemPrice : 0;
}

int32 UCartelManagerComponent::GetEquipmentCollectionQuantity(FName EquipmentID) {
    return PieOrdinaryCraft::IsEnabled(GetOwner()) ? FMath::Max(EquipmentCollection.FindRef(EquipmentID), 0) : 0;
}

void UCartelManagerComponent::GetEquipmentCollectionList(EEquipmentCollectionListFilters Filter, TArray<FEquipmentCollectionListItem>& OutList) {
    OutList.Reset();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }

    if (Filter != EEquipmentCollectionListFilters::ShowCollectionOnly && ShopDatabase)
    {
        for (FName ShopID : ShopDatabase->GetRowNames())
        {
            const FShopOfferData* Shop = FindPieShop(*this, ShopID);
            if (!Shop || Shop->ShopType != EShopType::EquipmentShop)
            {
                continue;
            }
            TArray<FShopOfferListItem> Offers;
            GetShopOfferRegular(ShopID, Offers);
            for (const FShopOfferListItem& Offer : Offers)
            {
                const FShopOfferItemConfig* Row = FindPieShopOffer(*this, ShopID, Offer.ItemId);
                if (Offer.ItemCurStock <= 0 || !Row || Row->ItemId != Offer.ItemId || !IsFixedRegularOffer(*Row))
                {
                    continue;
                }
                FEquipmentCollectionListItem& Entry = OutList.AddDefaulted_GetRef();
                Entry.EquipmentID = Offer.ItemId;
                Entry.OfferEntry.ShopID = ShopID;
                Entry.OfferEntry.ShopOfferID = Offer.ItemId;
                Entry.OfferEntry.QuantityAvailable = Offer.ItemCurStock;
                Entry.OfferShopPrice = Offer.ItemCurPrice;
                Entry.CollectionQuantity = GetEquipmentCollectionQuantity(Offer.ItemId);
            }
        }
    }
    if (Filter != EEquipmentCollectionListFilters::ShowOfferOnly)
    {
        for (const auto& Item : EquipmentCollection)
        {
            if (Item.Value > 0)
            {
                FEquipmentCollectionListItem& Entry = OutList.AddDefaulted_GetRef();
                Entry.EquipmentID = Item.Key;
                Entry.CollectionQuantity = Item.Value;
            }
        }
    }
}

TArray<FDrugMixListItem> UCartelManagerComponent::GetDrugMixesList() {
    return PieOrdinaryCraft::IsEnabled(GetOwner()) ? MakeMixList(DrugMixDatabase) : TArray<FDrugMixListItem>();
}

TArray<FDrugMixListItem> UCartelManagerComponent::GetDrugMixArchive() {
    return PieOrdinaryCraft::IsEnabled(GetOwner()) ? MakeMixList(DrugMixArchive) : TArray<FDrugMixListItem>();
}

TArray<FDeadDropPackageData> UCartelManagerComponent::GetDeadDropPackageList(FGuid DeadDropGuid) {
    TArray<FDeadDropPackageData> Packages;
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && DeadDropGuid.IsValid())
    {
        for (const FDeadDropPackageData& Package : DeadDropPackages)
        {
            if (Package.DeadDropGuid == DeadDropGuid)
            {
                Packages.Add(Package);
            }
        }
    }
    return Packages;
}

int32 UCartelManagerComponent::GetDaysTillRestock(FName ShopID, int32 CurDay) {
    return CurDay >= 1 ? FMath::Max(GetNextRestockDay(ShopID) - CurDay, 0) : 0;
}

int32 UCartelManagerComponent::GetCurShopBuyLimit(FName ShopID) {
    const FShopOfferData* Shop = FindPieShop(*this, ShopID);
    if (!Shop || Shop->BuyoutBudgetPerLevel.IsEmpty())
    {
        return 0;
    }
    const int32 Level = FMath::Clamp(GetShopReputationLevel(ShopID), 0, Shop->BuyoutBudgetPerLevel.Num() - 1);
    return FMath::Max(FMath::Max(Shop->BuyoutBudgetPerLevel[Level], 0) - FMath::Max(ShopCurBuyAmount.FindRef(ShopID), 0), 0);
}

int32 UCartelManagerComponent::GetCurClientCount(FName TownID) {
    int32 Count = 0;
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && !TownID.IsNone())
    {
        for (const TPair<FGuid, FCartelClientData>& Entry : CartelClients)
        {
            const FCartelCharacterData* Character = CartelCharacters.Find(Entry.Key);
            if (Character && Character->CharacterCurJob == ECartelCharacterJobType::Client &&
                Character->CharacterConfig.RelatedTown == TownID)
            {
                ++Count;
            }
        }
    }
    return Count;
}

void UCartelManagerComponent::GetClothesCollection(const FString& PlayerFilter, TArray<FInventoryObjectData>& OutClothes) {
    OutClothes.Reset();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }
    for (const auto& Entry : ClothesCollectionCartel)
    {
        const FString* PrivateOwner = ClothesPrivateAssigns.Find(Entry.Key);
        if (PlayerFilter.IsEmpty() || !PrivateOwner || PrivateOwner->IsEmpty() || *PrivateOwner == PlayerFilter)
        {
            OutClothes.Add(Entry.Value);
        }
    }
}

bool UCartelManagerComponent::GetClientHasOrder(FGuid ClientGuid) {
    const FCartelClientOrderData* Order = PieOrdinaryCraft::IsEnabled(GetOwner())
        ? CartelClientOrders.Find(ClientGuid) : nullptr;
    return Order && Order->CurOrderStatus != CompletedClientOrderStatus;
}

FCharacterStatData UCartelManagerComponent::GetCharacterStats(FGuid CharacterGuid) {
    return CharacterExists(CharacterGuid) ? CartelCharacterStats.FindRef(CharacterGuid) : FCharacterStatData{};
}

TArray<FPetAnimalData> UCartelManagerComponent::GetCartelPets() {
    TArray<FPetAnimalData> Pets;
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        CartelPets.GenerateValueArray(Pets);
    }
    return Pets;
}

FCartelClientOrderData UCartelManagerComponent::GetCartelClientOrderData(FGuid ClientGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        if (const FCartelClientOrderData* Order = CartelClientOrders.Find(ClientGuid))
        {
            return *Order;
        }
    }
    return FCartelClientOrderData{};
}

FCartelClientData UCartelManagerComponent::GetCartelClientData(FGuid ClientGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        if (const FCartelClientData* Client = CartelClients.Find(ClientGuid))
        {
            return *Client;
        }
    }
    return FCartelClientData{};
}

void UCartelManagerComponent::GetCartelCharacters(TArray<FCartelCharacterListItem>& OutList) {
    OutList.Reset();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }

    OutList.Reserve(CartelCharacters.Num());
    for (const auto& Character : CartelCharacters)
    {
        FCartelCharacterListItem& Item = OutList.AddDefaulted_GetRef();
        Item.CharacterGuid = Character.Key;
        Item.CharacterData = Character.Value;
        Item.CurJob = Character.Value.CharacterCurJob;
        Item.IsClient = CartelClients.Contains(Character.Key);
    }
}

FCharacterConfig UCartelManagerComponent::GetCartelCharacterMeta(FGuid CharacterGuid) {
    return GetCartelCharacterData(CharacterGuid).CharacterConfig;
}

FCartelCharacterData UCartelManagerComponent::GetCartelCharacterData(FGuid CharacterGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        if (const FCartelCharacterData* Entry = CartelCharacters.Find(CharacterGuid))
        {
            return *Entry;
        }
    }
    return FCartelCharacterData{};
}

ECartelCharacterJobType UCartelManagerComponent::GetCartelCharacterCurJob(FGuid CharacterGuid) {
    return GetCartelCharacterData(CharacterGuid).CharacterCurJob;
}

float UCartelManagerComponent::GetAllAccountsMoney() {
    double Total = 0.0;
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        for (const TPair<FGuid, FBankAccountData>& Entry : BankAccounts)
        {
            const FBankAccountData& Account = Entry.Value;
            if (Account.AccountCashCurrency == LocalBankCurrency &&
                FMath::IsFinite(Account.AccountCashTotal) && Account.AccountCashTotal >= 0.0f)
            {
                Total += Account.AccountCashTotal;
            }
        }
    }
    return static_cast<float>(FMath::Min(Total, static_cast<double>(TNumericLimits<float>::Max())));
}

void UCartelManagerComponent::GetAccountList(TArray<FBankAccountData>& AccountList) {
    AccountList.Reset();
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        BankAccounts.GenerateValueArray(AccountList);
    }
}

FBankAccountData UCartelManagerComponent::GetAccountData(FGuid AccountGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        if (const FBankAccountData* Account = BankAccounts.Find(AccountGuid))
        {
            return *Account;
        }
    }
    return FBankAccountData{};
}

void UCartelManagerComponent::GenerateShopSpecialOffer(FName ShopID) {
}

void UCartelManagerComponent::GenerateShopRotaryOffer(FName ShopID) {
}

void UCartelManagerComponent::GenerateNewCharacter(FName CharacterID, const FString& PlayerNetID, FCharacterConfig ConfigOverride, FGuid& GeneratedGuid) {
#if WITH_EDITOR
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }

    GeneratedGuid.Invalidate();
    if (!PlayerNetID.IsEmpty())
    {
        return;
    }

    FCartelCharacterData Entry;
    if (CharacterID.IsNone())
    {
        // TryGenerateClient supplies the population configuration built for its town.
        if (ConfigOverride.RelatedTown.IsNone() || ConfigOverride.IsTownInfluencer)
        {
            return;
        }
        Entry.CharacterConfig = MoveTemp(ConfigOverride);
    }
    else
    {
        if (!IsSpecialClientDefaultOverride(ConfigOverride))
        {
            return;
        }
        const FCharacterConfig* Row = CharacterDatabase
            ? CharacterDatabase->FindRow<FCharacterConfig>(CharacterID, TEXT("PIE special client"), false)
            : nullptr;
        if (!Row)
        {
            UE_LOG(LogTemp, Verbose, TEXT("PIE character: row %s absent from %s"),
                *CharacterID.ToString(), *GetNameSafe(CharacterDatabase));
            return;
        }
        Entry.CharacterConfig = *Row;
    }

    Entry.CharacterID = CharacterID;
    Entry.CharacterCurJob = ECartelCharacterJobType::AvailableClient;
    GeneratedGuid = FGuid::NewGuid();
    CartelCharacters.Add(GeneratedGuid, MoveTemp(Entry));
#endif
}




int32 UCartelManagerComponent::CountCartelRanks(bool HiredOnly) {
    int32 Count = 0;
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        for (const auto& Character : CartelCharacters)
        {
            const ECartelCharacterJobType Job = Character.Value.CharacterCurJob;
            if (Job == ECartelCharacterJobType::Dealer || Job == ECartelCharacterJobType::Spotter ||
                Job == ECartelCharacterJobType::Distributor || Job == ECartelCharacterJobType::LabTech ||
                Job == ECartelCharacterJobType::Muscle || (!HiredOnly && Job == ECartelCharacterJobType::AvailableCartel))
            {
                ++Count;
            }
        }
    }
    return Count;
}


void UCartelManagerComponent::ClientUpdateOrderStatus(FGuid ClientGuid, int32 OrderStatus) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || OrderStatus != CompletedClientOrderStatus)
    {
        return;
    }
    if (FCartelClientOrderData* Order = CartelClientOrders.Find(ClientGuid))
    {
        Order->CurOrderStatus = OrderStatus;
    }
}

void UCartelManagerComponent::ClientGenerateOrder(FGuid ClientGuid, FCartelClientOrderData OrderData) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !CartelClients.Contains(ClientGuid) ||
        GetClientHasOrder(ClientGuid) || OrderData.OrderContent.IsEmpty())
    {
        return;
    }
    for (const auto& Product : OrderData.OrderContent)
    {
        if (Product.Key.IsNone() || Product.Value <= 0)
        {
            return;
        }
    }
    CartelClientOrders.Add(ClientGuid, MoveTemp(OrderData));
    // The cooked component's ReceiveTick dispatches TickMessages.
    if (!IsComponentTickEnabled())
    {
        SetComponentTickEnabled(true);
    }
}

void UCartelManagerComponent::ClearPetStation(FGuid PetGuid) {
    AssignPetStation(PetGuid, FGuid());
}

void UCartelManagerComponent::ClearPetMaster(FGuid PetGuid) {
    AssignPetMaster(PetGuid, FString());
}

void UCartelManagerComponent::ClearCharacterSlaves(FGuid MasterGuid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }

    FCartelCharacterData* Master = CartelCharacters.Find(MasterGuid);
    if (!Master)
    {
        return;
    }

    const TArray<FGuid> Slaves = MoveTemp(Master->CharacterAssignedSlaves);
    Master->CharacterAssignedSlaves.Reset();
    for (const FGuid& SlaveGuid : Slaves)
    {
        if (FCartelCharacterData* Slave = CartelCharacters.Find(SlaveGuid);
            Slave && Slave->CharacterAssignedMaster == MasterGuid)
        {
            Slave->CharacterAssignedMaster.Invalidate();
        }
    }
}

bool UCartelManagerComponent::CheckPetUnlocked(FName PetID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || PetID.IsNone())
    {
        return false;
    }
    const FGuid* Guid = CartelPetGuids.Find(PetID);
    const FPetAnimalData* Pet = Guid ? CartelPets.Find(*Guid) : nullptr;
    return Pet && Pet->PetID == PetID;
}

bool UCartelManagerComponent::CheckClientOrderTime(FGuid ClientGuid, FTimeData CurTime) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return false;
    }
    const FCartelClientData* Client = CartelClients.Find(ClientGuid);
    const auto IsClockTime = [](const FTimeData& Time)
    {
        return Time.TimeDay >= 1 && Time.TimeHour >= 0 && Time.TimeHour < 24 &&
            Time.TimeMinute >= 0 && Time.TimeMinute < 60;
    };
    if (!Client || !IsClockTime(Client->ClientNextOrder) || !IsClockTime(CurTime))
    {
        return false;
    }
    const FTimeData& Due = Client->ClientNextOrder;
    if (CurTime.TimeDay != Due.TimeDay)
    {
        return CurTime.TimeDay > Due.TimeDay;
    }
    return CurTime.TimeHour * 60 + CurTime.TimeMinute >= Due.TimeHour * 60 + Due.TimeMinute;
}

void UCartelManagerComponent::CharStatAddSale(FGuid CharGuid, int32 SaleGrams) {
    FCharacterStatData* Stats = CharacterExists(CharGuid) ? CartelCharacterStats.Find(CharGuid) : nullptr;
    if (Stats && SaleGrams > 0 && Stats->SalesTotal < MAX_int32 && Stats->SaleGrams <= MAX_int32 - SaleGrams)
    {
        ++Stats->SalesTotal;
        Stats->SaleGrams += SaleGrams;
    }
}

void UCartelManagerComponent::CharStatAddRep(FGuid CharGuid, float RepAmount) {
    FCharacterStatData* Stats = CharacterExists(CharGuid) ? CartelCharacterStats.Find(CharGuid) : nullptr;
    if (Stats && FMath::IsFinite(RepAmount) && FMath::IsFinite(Stats->Reputation + RepAmount))
    {
        Stats->Reputation += RepAmount;
    }
}

void UCartelManagerComponent::CharacterRemoveSubstance(FGuid CharacterGuid, FSubstanceContentsData Substance) {
    FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (!Character || !IsValidCharacterSubstance(Substance))
    {
        return;
    }
    bool Changed = false;
    auto& Contents = Character->CharPossesions.PossesedSubstances;
    for (int32 Index = 0; Index < Contents.Num() && Substance.GramAmount > 0.0f;)
    {
        auto& Entry = Contents[Index];
        if (!IsSameCharacterSubstance(Entry, Substance) || !IsValidCharacterSubstance(Entry))
        {
            ++Index;
            continue;
        }
        Changed = true;
        const float Taken = FMath::Min(Entry.GramAmount, Substance.GramAmount);
        Substance.GramAmount -= Taken;
        Entry.GramAmount -= Taken;
        if (Entry.GramAmount <= 0.0f)
        {
            Contents.RemoveAt(Index);
        }
        else
        {
            ++Index;
        }
    }
    if (Changed)
    {
        CharacterDataChanged(CharacterGuid);
    }
}

void UCartelManagerComponent::CharacterRemoveMoney(FGuid CharacterGuid, int32 CashAmount) {
    FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (Character && CashAmount > 0 && CashAmount <= Character->CharPossesions.PossesedCash)
    {
        Character->CharPossesions.PossesedCash -= CashAmount;
        CharacterDataChanged(CharacterGuid);
    }
}

void UCartelManagerComponent::CharacterRemoveDrug(FGuid CharacterGuid, FName DrugID, float Amount) {
}


void UCartelManagerComponent::CharacterGiveSubstance(FGuid CharacterGuid, FSubstanceContentsData Substance) {
    FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (!Character || !IsValidCharacterSubstance(Substance))
    {
        return;
    }
    auto& Contents = Character->CharPossesions.PossesedSubstances;
    FSubstanceContentsData* Existing = Contents.FindByPredicate([&Substance](const FSubstanceContentsData& Entry)
    {
        return IsSameCharacterSubstance(Entry, Substance);
    });
    if (Existing)
    {
        const float NewAmount = Existing->GramAmount + Substance.GramAmount;
        if (!FMath::IsFinite(NewAmount))
        {
            return;
        }
        Existing->GramAmount = NewAmount;
    }
    else
    {
        Contents.Add(Substance);
    }
    CharacterDataChanged(CharacterGuid);
}

void UCartelManagerComponent::CharacterGiveMoney(FGuid CharacterGuid, int32 CashAmount) {
    FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (Character && CashAmount > 0 && Character->CharPossesions.PossesedCash <= MAX_int32 - CashAmount)
    {
        Character->CharPossesions.PossesedCash += CashAmount;
        CharacterDataChanged(CharacterGuid);
    }
}

bool UCartelManagerComponent::CharacterExists(FGuid CharacterGuid) {
    return PieOrdinaryCraft::IsEnabled(GetOwner()) && CharacterGuid.IsValid() && CartelCharacters.Contains(CharacterGuid);
}



void UCartelManagerComponent::AssignPetStation(FGuid PetGuid, FGuid StationGuid) {
    FPetAnimalData* Pet = PieOrdinaryCraft::IsEnabled(GetOwner()) ? CartelPets.Find(PetGuid) : nullptr;
    if (Pet && Pet->PetAssignedStation != StationGuid)
    {
        Pet->PetAssignedStation = StationGuid;
        PetDataChanged();
    }
}

void UCartelManagerComponent::AssignPetMaster(FGuid PetGuid, const FString& PetMaster) {
    FPetAnimalData* Pet = PieOrdinaryCraft::IsEnabled(GetOwner()) ? CartelPets.Find(PetGuid) : nullptr;
    if (Pet && Pet->PetFollowMaster != PetMaster)
    {
        Pet->PetFollowMaster = PetMaster;
        PetDataChanged();
    }
}

bool UCartelManagerComponent::AssignCharacterToMaster(FGuid SlaveGuid, FGuid MasterGuid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !SlaveGuid.IsValid() ||
        !MasterGuid.IsValid() || SlaveGuid == MasterGuid || !CartelClients.Contains(SlaveGuid))
    {
        return false;
    }

    FCartelCharacterData* Client = CartelCharacters.Find(SlaveGuid);
    FCartelCharacterData* Recipient = CartelCharacters.Find(MasterGuid);
    if (!Client || Client->CharacterCurJob != ECartelCharacterJobType::Client ||
        !Recipient || Recipient->CharacterPlayerNetID.IsEmpty() ||
        Recipient->CharacterCurJob == ECartelCharacterJobType::Client)
    {
        return false;
    }

    if (Client->CharacterAssignedMaster != MasterGuid)
    {
        if (FCartelCharacterData* OldMaster = CartelCharacters.Find(Client->CharacterAssignedMaster))
        {
            OldMaster->CharacterAssignedSlaves.Remove(SlaveGuid);
        }
        Client->CharacterAssignedMaster = MasterGuid;
    }
    Recipient->CharacterAssignedSlaves.AddUnique(SlaveGuid);
    return true;
}

void UCartelManagerComponent::AssignCharacterTerrainSpot(FGuid CharacterGuid, FGuid TerrainSpotGuid) {
    FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (Character && Character->CharacterAssignedTerrainSpot != TerrainSpotGuid)
    {
        Character->CharacterAssignedTerrainSpot = TerrainSpotGuid;
        CharacterDataChanged(CharacterGuid);
    }
}

void UCartelManagerComponent::AssignCharacterJob(FGuid CharacterGuid, ECartelCharacterJobType Job) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && Job == ECartelCharacterJobType::Client)
    {
        if (FCartelCharacterData* Entry = CartelCharacters.Find(CharacterGuid);
            Entry && Entry->CharacterCurJob == ECartelCharacterJobType::AvailableClient)
        {
            Entry->CharacterCurJob = Job;
            if (!Entry->CharacterID.IsNone())
            {
                // AddNewSpecialClient only assigns the job. TryGenerateClient
                // registers the ordinary client itself with its next-order time.
                FCartelClientData Client;
                Client.ClientCharacterGuid = CharacterGuid;
                AddNewClient(CharacterGuid, MoveTemp(Client));
            }
        }
    }
}

void UCartelManagerComponent::AssignCharacterHideout(FGuid CharacterGuid, FName HideoutID) {
    FCartelCharacterData* Character = CharacterExists(CharacterGuid) ? CartelCharacters.Find(CharacterGuid) : nullptr;
    if (Character && Character->CharacterAssignedHideoutID != HideoutID)
    {
        Character->CharacterAssignedHideoutID = HideoutID;
        CharacterDataChanged(CharacterGuid);
    }
}

void UCartelManagerComponent::ArchiveMix(FGuid MixGuid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !MixGuid.IsValid())
    {
        return;
    }
    FMixProportions Mix;
    if (DrugMixDatabase.RemoveAndCopyValue(MixGuid, Mix))
    {
        DrugMixArchive.Add(MixGuid, MoveTemp(Mix));
        DrugMixRemoved(MixGuid);
    }
}

void UCartelManagerComponent::AddShopReputationPoints(FName ShopID, float Amount) {
    if (FMath::IsFinite(Amount) && Amount != 0.0f)
    {
        SetShopReputationPoints(ShopID, GetShopReputationPoints(ShopID) + Amount);
    }
}

void UCartelManagerComponent::AddShopBuyLimit(FName ShopID, int32 Quantity) {
    const int32 Remaining = GetCurShopBuyLimit(ShopID);
    if (Quantity > 0 && Quantity <= Remaining)
    {
        int32& Used = ShopCurBuyAmount.FindOrAdd(ShopID);
        Used = FMath::Max(Used, 0) + Quantity;
    }
}

FGuid UCartelManagerComponent::AddNewMix(FMixProportions MixProportions) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || MixProportions.Proportions.IsEmpty())
    {
        return {};
    }
    for (const FMixEntry& Entry : MixProportions.Proportions)
    {
        if (Entry.SubstanceID.IsNone() || !FMath::IsFinite(Entry.SubstancePercent) || Entry.SubstancePercent <= 0.0f)
        {
            return {};
        }
    }
    const FGuid MixGuid = FGuid::NewGuid();
    DrugMixDatabase.Add(MixGuid, MoveTemp(MixProportions));
    return MixGuid;
}

void UCartelManagerComponent::AddNewClient(FGuid CharacterGuid, FCartelClientData ClientData) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !CharacterGuid.IsValid() ||
        CartelClients.Contains(CharacterGuid) || ClientData.ClientTotalSales < 0 ||
        (ClientData.ClientCharacterGuid.IsValid() && ClientData.ClientCharacterGuid != CharacterGuid))
    {
        return;
    }
    ClientData.ClientCharacterGuid = CharacterGuid;
    CartelClients.Add(CharacterGuid, MoveTemp(ClientData));
}

void UCartelManagerComponent::AddEquipmentToCollection(FName EquipmentID, int32 Quantity) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || Quantity <= 0 || !EquipmentDatabase || EquipmentID.IsNone()
        || EquipmentDatabase->GetRowStruct() != FHideoutEquipmentData::StaticStruct()
        || !EquipmentDatabase->FindRow<FHideoutEquipmentData>(EquipmentID, TEXT("PIE equipment collection"), false))
    {
        return;
    }

    const int32 Current = GetEquipmentCollectionQuantity(EquipmentID);
    if (Current <= MAX_int32 - Quantity)
    {
        EquipmentCollection.Add(EquipmentID, Current + Quantity);
        EquipmentCollectionChanged();
    }
}

void UCartelManagerComponent::AddEquipmentOffer(FName EquipmentID, FName ShopID, int32 Quantity, bool& New) {
    New = false;
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || EquipmentID.IsNone() || ShopID.IsNone() || Quantity <= 0)
    {
        return;
    }
    FEquipmentOfferData& Equipment = EquipmentOffer.FindOrAdd(EquipmentID);
    if (!Equipment.OfferList.Contains(ShopID))
    {
        FEquipmentOfferEntry& Entry = Equipment.OfferList.Add(ShopID);
        Entry.ShopOfferID = EquipmentID;
        Entry.ShopID = ShopID;
        Entry.QuantityAvailable = Quantity;
        New = true;
    }
}

void UCartelManagerComponent::AddDeadDropPackage(FDeadDropPackageData PackageData) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !PackageData.DeadDropGuid.IsValid() ||
        !CharacterExists(PackageData.DealerGuid) || PackageData.PackageContents.IsEmpty() ||
        !FMath::IsFinite(PackageData.PackageTimer) || PackageData.PackageTimer < 0.0f)
    {
        return;
    }
    for (const FSubstanceContentsData& Entry : PackageData.PackageContents)
    {
        if (!IsValidCharacterSubstance(Entry))
        {
            return;
        }
    }
    DeadDropPackages.Add(MoveTemp(PackageData));
    DeadDropPackagesChanged();
}

void UCartelManagerComponent::AddClothToCollection(FInventoryObjectData ClothData, const FString& PrivatePlayerID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !ClothData.StackGuid.IsValid() || ClothData.ItemId.IsNone() ||
        ClothData.CurStack != 1 || ClothesCollectionCartel.Contains(ClothData.StackGuid))
    {
        return;
    }
#if WITH_EDITOR
    // The wardrobe deposit Blueprint holds the source payload for its grid
    // debit. Assign a separate identity to the new collection entry.
    const FFrame* Frame = FFrame::GetThreadLocalTopStackFrame();
    const auto* Pawn = Frame ? Cast<APawn>(Frame->Object) : nullptr;
    if (Pawn && Pawn->IsLocallyControlled() && Pawn->GetWorld() == GetWorld() && Frame->Node &&
        Frame->Node->GetFName() == TEXT("ExecuteUbergraph_BP_PlayerCharacter"))
    {
        const auto* SourceProperty = FindFProperty<FStructProperty>(Pawn->GetClass(), TEXT("MemCollectionCloth"));
        const auto* Source = SourceProperty && SourceProperty->Struct == FInventoryObjectData::StaticStruct()
            ? SourceProperty->ContainerPtrToValuePtr<FInventoryObjectData>(Pawn) : nullptr;
        if (Source && Source->StackGuid == ClothData.StackGuid && Source->ItemId == ClothData.ItemId)
        {
            ClothData.StackGuid = FGuid::NewGuid();
        }
    }
#endif
    const FGuid ClothGuid = ClothData.StackGuid;
    ClothesCollectionCartel.Add(ClothGuid, MoveTemp(ClothData));
    if (!PrivatePlayerID.IsEmpty())
    {
        ClothesPrivateAssigns.Add(ClothGuid, PrivatePlayerID);
    }
    ClothCollectionChanged();
}

void UCartelManagerComponent::AddBankMoney(float CashAmount) {
    AddAccountMoney(MainBankAccount, CashAmount);
}

void UCartelManagerComponent::AddAccountMoney(FGuid AccountGuid, float CashAmount) {
    const FBankAccountData* Account = BankAccounts.Find(AccountGuid);
    if (Account && FMath::IsFinite(CashAmount) && CashAmount > 0.0f)
    {
        SetAccountMoney(AccountGuid, Account->AccountCashTotal + CashAmount);
    }
}


