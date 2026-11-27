#pragma once

#include "Core.hpp"
#include "String.hpp"

namespace Coral {

	class Type;
	class Attribute;

	class FieldInfo
	{
	public:
		String GetName() const;
		Type& GetType();

		TypeAccessibility GetAccessibility() const;

		bool IsStatic() const;
		bool IsLiteral() const;
		bool IsInitOnly() const;

		std::vector<Attribute> GetAttributes() const;

	private:
		ManagedHandle m_Handle = -1;
		Type* m_Type = nullptr;

		friend class Type;
	};
	
}
