#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AuthorCityCommandlet.generated.h"

UCLASS()
class UAuthorCityCommandlet final : public UCommandlet
{
    GENERATED_BODY()

public:
    UAuthorCityCommandlet();
    virtual int32 Main(const FString& Params) override;
};
