#include "../../../include/haxsdk/unity/modules/unity_ai.h"

namespace Unity
{
    System::Type NavMeshHit::typeof()
    {
        static System::Type s_Type = System::Type::GetType("UnityEngine.AIModule", ConstHash("UnityEngine.AI"), ConstHash("NavMeshHit"), true);
        return s_Type;
    }

    System::Type NavMesh::typeof()
    {
        static System::Type s_Type = System::Type::GetType("UnityEngine.AIModule", ConstHash("UnityEngine.AI"), ConstHash("NavMesh"), true);
        return s_Type;
    }

    bool NavMesh::SamplePosition(const Vector3& pos, NavMeshHit* hit, float maxDist, int areaMask)
    {
        static auto s_Method = NavMesh::typeof().GetMethod(ConstHash("SamplePosition_Injected"), nullptr, true).Wrap();
        return s_Method.InternalCall<bool>(&pos, hit, maxDist, areaMask);
    }
}