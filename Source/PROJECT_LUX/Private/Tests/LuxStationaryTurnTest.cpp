#include "Player/LuxViewBodyRotationComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLuxStationaryTurnTest,
	"LUX.ViewBody.StationaryTurn", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLuxStationaryTurnTest::RunTest(const FString& Parameters)
{
	for (const int32 FPS : {30, 60, 144})
	{
		const float Dt = 1.0f / FPS;
		auto NewBody = []() { return NewObject<ULuxViewBodyRotationComponent>(); };
		auto Step = [&](ULuxViewBodyRotationComponent* Body, float Yaw)
		{
			const float Delta = Body->UpdateViewState(Yaw);
			Body->UpdateStationaryTurn(Dt, Delta);
			return Body->ContinuousPresentationViewYaw - Body->ContinuousVisualBodyYaw;
		};
		ULuxViewBodyRotationComponent* Body = NewBody();
		Step(Body, 70.0f);
		for (int32 Frame = 0; Frame < 5 * FPS; ++Frame) { Step(Body, 70.0f); }
		TestEqual(TEXT("Held 70 degree glance does not turn"), Body->VisualBodyYaw, 0.0f);
		TestEqual(TEXT("Held glance creates no clip request"), Body->TurnInPlaceRequestId, uint16(0));

		for (const float Speed : {90.0f, 360.0f, 1080.0f})
		{
			for (const float Sign : {-1.0f, 1.0f})
			{
				Body = NewBody();
				float ViewYaw = 0.0f;
				double PreviousBody = 0.0;
				for (int32 Frame = 0; Frame < FPS * 3; ++Frame)
				{
					ViewYaw += Sign * Speed * Dt;
					const double Residual = Step(Body, ViewYaw);
					if (FMath::Abs(Residual) > 100.001 || Sign * Residual < -0.001
						|| Sign * (Body->ContinuousVisualBodyYaw - PreviousBody) < -0.001)
					{
						AddError(FString::Printf(TEXT("Spin failed: fps=%d speed=%.0f sign=%.0f residual=%.3f"), FPS, Speed, Sign, Residual));
						return false;
					}
					PreviousBody = Body->ContinuousVisualBodyYaw;
				}
				TestTrue(TEXT("Continuous spin produces foot steps"), Body->TurnInPlaceRequestId > 0);
				const double BeforeReverse = Body->ContinuousVisualBodyYaw;
				ViewYaw -= Sign * 30.0f;
				Step(Body, ViewYaw);
				TestTrue(TEXT("Reversal releases old direction immediately"),
					Sign * (Body->ContinuousVisualBodyYaw - BeforeReverse) <= 0.001);
			}
		}

		Body = NewBody();
		Step(Body, 170.0f);
		TestTrue(TEXT("170 degree flick is not mistaken for a teleport"), Body->VisualBodyYaw < 170.0f);
		TestTrue(TEXT("Single flick is anatomically bounded"), FMath::Abs(Body->GetViewBodyResidualYaw()) <= 100.001f);
		for (int32 Frame = 0; Frame < FPS * 2; ++Frame) { Step(Body, 170.0f); }
		TestFalse(TEXT("Committed turn settles after flick"), Body->bTurnInPlaceActive);
		TestTrue(TEXT("Settle retains look residual"), FMath::Abs(Body->GetViewBodyResidualYaw() - 20.0f) < 0.3f);
		Step(Body, -10.0f);
		TestTrue(TEXT("180 degree reversal remains bounded"), FMath::Abs(Body->GetViewBodyResidualYaw()) <= 100.001f);
		Body->bMovingForPresentation = true;
		TestFalse(TEXT("Movement takes over stationary policy"), Body->UpdateStationaryTurn(Dt, 0.0f));
		TestFalse(TEXT("Movement cancels foot turn"), Body->bTurnInPlaceActive);
	}
	return true;
}
#endif
