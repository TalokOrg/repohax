#include "../../../include/haxsdk/unity/modules/unity_photon.h"

namespace Unity::Photon
{
    System::Type Player::typeof()
    {
        static System::Type s_Type = System::Type::GetType("PhotonRealtime", ConstHash("Photon.Realtime"), ConstHash("Player"), true);
        return s_Type;
    }

    System::String Player::nickName() const
    {
        THROW_IF_NULL();
        static uint32_t s_Field = typeof().GetField(ConstHash("nickName"), true).GetFieldOffset();
        return *(System::String*)((char*)m_Ptr + s_Field);
    }

    int Player::actorNumber() const
    {
        THROW_IF_NULL();
        static uint32_t s_Field = typeof().GetField(ConstHash("actorNumber"), true).GetFieldOffset();
        return *(int*)((char*)m_Ptr + s_Field);
    }

    System::Type PhotonView::typeof()
    {
        static System::Type s_Type = System::Type::GetType("PhotonUnityNetworking", ConstHash("Photon.Pun"), ConstHash("PhotonView"), true);
        return s_Type;
    }

    Player PhotonView::GetOwner()
    {
        THROW_IF_NULL();
        static auto s_Method = typeof().GetMethod(ConstHash("get_Owner"), nullptr, true).Wrap();
        return s_Method.Call<Player>(*this);
    }

    int PhotonView::viewIdField()
    {
        THROW_IF_NULL();
        static auto s_Field = typeof().GetField(ConstHash("viewIdField"), true).GetFieldOffset();
        return *(int*)((char*)m_Ptr + s_Field);
    }

    void PhotonView::RPC(System::String methodName, RpcTarget target, System::Array<System::Object> parameters)
    {
        THROW_IF_NULL();
        static auto s_Method = PhotonView::typeof().GetMethod(ConstHash("RPC"), "System.Void(System.String,Photon.Pun.RpcTarget,System.Object[])", true).Wrap();
        return s_Method.Call<void>(*this, methodName, target, parameters);
    }

    System::Type PhotonNetwork::typeof()
    {
        static System::Type s_Type = System::Type::GetType("PhotonUnityNetworking", ConstHash("Photon.Pun"), ConstHash("PhotonNetwork"), true);
        return s_Type;
    }

    bool& PhotonView::IsMine()
    {
        THROW_IF_NULL();
        static uint32_t s_Offset = PhotonView::typeof().GetField(ConstHash("<IsMine>k__BackingField"), true).GetFieldOffset();
        return *(bool*)((char*)GetPtr() + s_Offset);
    }

    Unity::GameObject PhotonNetwork::InstantiateRoomObject(System::String name, const Unity::Vector3& position, const Unity::Quaternion& rotation, char8_t group, void* data)
    {
        static auto s_Method = typeof().GetMethod(ConstHash("InstantiateRoomObject"), nullptr, true).Wrap();

        if constexpr (HAX_UNITY_IS_MONO)
            return s_Method.Call<Unity::GameObject>(name, System::Box(position), System::Box(rotation), group, data);
        else
            return s_Method.Call<Unity::GameObject>(name, position, rotation, group, data);
    }

    Unity::GameObject PhotonNetwork::InstantiateItem(System::String prefabName, const Vector3& position, const Quaternion& rotation)
    {
        static auto s_Method = typeof().GetMethod(ConstHash("InstantiateItem"), nullptr, true).Wrap();

        if constexpr (HAX_UNITY_IS_MONO)
            return s_Method.Call<Unity::GameObject>(prefabName, System::Box(position), System::Box(rotation));
        else
            return s_Method.Call<Unity::GameObject>(prefabName, position, rotation);
    }

    void PhotonNetwork::Destroy(GameObject targetGo)
    {
        static auto s_Method = typeof().GetMethod(ConstHash("Destroy"), "System.Void(UnityEngine.GameObject)", true).Wrap();
        s_Method.Call<void>(targetGo);
    }

    Player PhotonNetwork::GetMasterClient()
    {
        static auto s_Method = typeof().GetMethod(ConstHash("get_MasterClient"), nullptr, true).Wrap();
        return s_Method.Call<Player>();
    }

    bool PhotonNetwork::GetOfflineMode()
    {
        static bool* s_Field = (bool*)typeof().GetField(ConstHash("offlineMode"), true).GetStaticAddress();
        return *s_Field;
    }
}