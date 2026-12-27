// Grand Theft Automechatroniker

#include "PersonModels.h"
#include "AutoModel.h"

#include "ModelData/PersonBuenzli.inl"
#include "ModelData/PersonCasual.inl"
#include "ModelData/PersonEdi.inl"
#include "ModelData/PersonGrandma.inl"
#include "ModelData/PersonGym.inl"
#include "ModelData/PersonHeavy.inl"
#include "ModelData/PersonHufschmid.inl"
#include "ModelData/PersonHunter.inl"
#include "ModelData/PersonKevin.inl"
#include "ModelData/PersonManager.inl"
#include "ModelData/PersonOffice.inl"
#include "ModelData/PersonPolice.inl"
#include "ModelData/PersonPolicewoman.inl"
#include "ModelData/PersonSenior.inl"
#include "ModelData/PersonSoldier.inl"
#include "ModelData/PersonSpecial.inl"
#include "ModelData/PersonWorker.inl"

namespace PersonModels
{
	const FPersonModel& Get(int32 Kind)
	{
		static const FPersonModel People[] = {
			{ TEXT("Office"), &AutoData_PersonOffice::Model, AutoData_PersonOffice::Joints, AutoData_PersonOffice::Looks, UE_ARRAY_COUNT(AutoData_PersonOffice::Looks), false, false, 0.2f },
			{ TEXT("Worker"), &AutoData_PersonWorker::Model, AutoData_PersonWorker::Joints, AutoData_PersonWorker::Looks, UE_ARRAY_COUNT(AutoData_PersonWorker::Looks), false, false, 0.65f },
			{ TEXT("Senior"), &AutoData_PersonSenior::Model, AutoData_PersonSenior::Joints, AutoData_PersonSenior::Looks, UE_ARRAY_COUNT(AutoData_PersonSenior::Looks), false, true, 0.25f },
			{ TEXT("Gym"), &AutoData_PersonGym::Model, AutoData_PersonGym::Joints, AutoData_PersonGym::Looks, UE_ARRAY_COUNT(AutoData_PersonGym::Looks), false, false, 0.5f },
			{ TEXT("Casual"), &AutoData_PersonCasual::Model, AutoData_PersonCasual::Joints, AutoData_PersonCasual::Looks, UE_ARRAY_COUNT(AutoData_PersonCasual::Looks), true, false, 0.05f },
			{ TEXT("Manager"), &AutoData_PersonManager::Model, AutoData_PersonManager::Joints, AutoData_PersonManager::Looks, UE_ARRAY_COUNT(AutoData_PersonManager::Looks), true, false, 0.1f },
			{ TEXT("Grandma"), &AutoData_PersonGrandma::Model, AutoData_PersonGrandma::Joints, AutoData_PersonGrandma::Looks, UE_ARRAY_COUNT(AutoData_PersonGrandma::Looks), true, true, 0.5f },
			{ TEXT("Heavy"), &AutoData_PersonHeavy::Model, AutoData_PersonHeavy::Joints, AutoData_PersonHeavy::Looks, UE_ARRAY_COUNT(AutoData_PersonHeavy::Looks), false, false, 1.0f },
			{ TEXT("Police"), &AutoData_PersonPolice::Model, AutoData_PersonPolice::Joints, AutoData_PersonPolice::Looks, UE_ARRAY_COUNT(AutoData_PersonPolice::Looks), false, false, 0.35f },
			{ TEXT("Policewoman"), &AutoData_PersonPolicewoman::Model, AutoData_PersonPolicewoman::Joints, AutoData_PersonPolicewoman::Looks, UE_ARRAY_COUNT(AutoData_PersonPolicewoman::Looks), true, false, 0.15f },
			{ TEXT("Special"), &AutoData_PersonSpecial::Model, AutoData_PersonSpecial::Joints, AutoData_PersonSpecial::Looks, UE_ARRAY_COUNT(AutoData_PersonSpecial::Looks), false, false, 0.55f },
			{ TEXT("Soldier"), &AutoData_PersonSoldier::Model, AutoData_PersonSoldier::Joints, AutoData_PersonSoldier::Looks, UE_ARRAY_COUNT(AutoData_PersonSoldier::Looks), false, false, 0.5f },
			{ TEXT("Kevin"), &AutoData_PersonKevin::Model, AutoData_PersonKevin::Joints, AutoData_PersonKevin::Looks, UE_ARRAY_COUNT(AutoData_PersonKevin::Looks), false, false, 0.2f },
			{ TEXT("Buenzli"), &AutoData_PersonBuenzli::Model, AutoData_PersonBuenzli::Joints, AutoData_PersonBuenzli::Looks, UE_ARRAY_COUNT(AutoData_PersonBuenzli::Looks), false, true, 0.7f },
			{ TEXT("Edi"), &AutoData_PersonEdi::Model, AutoData_PersonEdi::Joints, AutoData_PersonEdi::Looks, UE_ARRAY_COUNT(AutoData_PersonEdi::Looks), false, false, 0.35f },
			{ TEXT("Hufschmid"), &AutoData_PersonHufschmid::Model, AutoData_PersonHufschmid::Joints, AutoData_PersonHufschmid::Looks, UE_ARRAY_COUNT(AutoData_PersonHufschmid::Looks), true, true, 0.4f },
			{ TEXT("Hunter"), &AutoData_PersonHunter::Model, AutoData_PersonHunter::Joints, AutoData_PersonHunter::Looks, UE_ARRAY_COUNT(AutoData_PersonHunter::Looks), false, false, 0.5f },
		};
		static_assert(UE_ARRAY_COUNT(People) == NumAll);
		return People[FMath::Clamp(Kind, 0, NumAll - 1)];
	}
}
