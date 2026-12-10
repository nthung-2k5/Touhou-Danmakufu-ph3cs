#pragma once

#define nameof(x) #x

#define GETTER(methodName, propertyName)                                                                               \
  auto methodName() const { return propertyName; }
#define SETTER(methodName, propertyName)                                                                               \
  void methodName(auto value) { propertyName = value; }

#define PROPERTY(methodName, propertyName)                                                                             \
  GETTER(methodName, propertyName)                                                                                     \
  SETTER(methodName, propertyName)
