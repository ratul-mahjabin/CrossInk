#pragma once

#include "activities/Activity.h"
#include "inkpet/InkPetGame.h"

// One Scholar's trophy page: the graduated pet and what you read together.
// With celebration set it is the graduation screen shown once.
class InkPetScholarActivity final : public Activity {
 public:
  InkPetScholarActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, inkpet::Scholar scholar,
                        bool celebration);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  inkpet::Scholar scholar;
  bool celebration;
};
