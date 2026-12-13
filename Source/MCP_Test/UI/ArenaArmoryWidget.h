// Armory screen after a boss: pick a new weapon (with a random variant), empower a held weapon,
// or take a giga modifier. When both slots are full, a second page asks which weapon to drop.
// Built in C++, no widget asset.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArenaArmoryWidget.generated.h"

class UArenaWeaponComponent;
class UVerticalBox;
class UHorizontalBox;
class UTextBlock;
class UButton;

UCLASS(NotBlueprintable)
class MCP_TEST_API UArenaArmoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UArenaWeaponComponent* InWeapons);

	// For the screen's face (DrogScreens.cpp): 0-4 card, 10/11 slot, 20 back, 30 reroll.
	void PickFromScreen(int32 Action) { Pick(Action); }
	int32 GetChosenOffer() const { return ChosenOffer; }
	UArenaWeaponComponent* GetWeapons() const { return Weapons.Get(); }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void ShowOffers();
	void ShowReplace();
	UTextBlock* MakeText(const FString& Text, float Size, const FLinearColor& Color, bool bWrap = false);
	UButton* MakeCard(float Width, float Height, UVerticalBox*& OutContent);

	UFUNCTION() void OnCard0();
	UFUNCTION() void OnCard1();
	UFUNCTION() void OnCard2();
	UFUNCTION() void OnCard3();
	UFUNCTION() void OnCard4();
	UFUNCTION() void OnSlot0();
	UFUNCTION() void OnSlot1();
	UFUNCTION() void OnBack();
	UFUNCTION() void OnReroll();

	void Pick(int32 Action);

	TWeakObjectPtr<UArenaWeaponComponent> Weapons;

	UPROPERTY() TObjectPtr<UTextBlock> Title;
	UPROPERTY() TObjectPtr<UTextBlock> Subtitle;
	UPROPERTY() TObjectPtr<UHorizontalBox> Row;
	UPROPERTY() TObjectPtr<UTextBlock> Footer;
	UPROPERTY() TObjectPtr<UButton> FirstButton;

	int32 ChosenOffer = -1;
	// Clicks are applied one frame later (closing a widget inside its own OnClicked
	// broke mouse input in this project, see the vault's upgrade card bug).
	int32 PendingAction = -1; // 0-3 card, 10/11 slot, 20 back
	bool bFocusPending = false;
};
