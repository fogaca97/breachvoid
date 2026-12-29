#pragma once

#include "Components/Widget.h"
#include "../BreachMap.h"
#include "BreachMapPreview.generated.h"

class SBreachMapPreview;

UCLASS()
class UBreachMapPreview : public UWidget
{
    GENERATED_BODY()

public:
    void SetManifest(const FBreachMapDescriptor& Map);
    void CycleMode();
    void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
    TSharedRef<SWidget> RebuildWidget() override;

private:
    TSharedPtr<SBreachMapPreview> Preview;
    FBreachMapDescriptor Manifest;
};
